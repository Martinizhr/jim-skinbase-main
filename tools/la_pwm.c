/*
 * la_pwm: drive both generator outputs (PWM1, PWM2) of the Kingst LA1016 from
 * ONE process. sigrok-cli resets the other output on every call, so it cannot
 * hold PiPWM on PWM2 while moving the footswitch on PWM1.
 *
 * Usage: la_pwm STEP [STEP ...]     steps run left to right
 *   1=off | 2=off        output disabled (the pin then sits LOW)
 *   1=FREQ:DUTY          e.g. 2=1000:75 (Hz, percent); DUTY 100 = constant HIGH
 *   wait=MS              pause
 *   capture=FILE:RATE_HZ:SAMPLES
 *                        start a capture of CH0..CH15 in the background; the
 *                        following steps run while it records. Raw file: one
 *                        little-endian 16-bit word per sample (bit n = CHn).
 *                        The program waits for the capture to finish at the end.
 * The outputs keep their last setting after the program ends.
 *
 * Bench wiring: PWM1 -> P410 footswitch (LOW = pressed), PWM2 -> P104 PiPWM.
 *   release: 1=1000:100      press: 1=off
 *
 * Build: tools/la_pwm_build.sh
 */
#include <libsigrok/libsigrok.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

static struct sr_dev_inst *sdi;
static struct sr_session *session;
static FILE *cap_file;
static int cap_running;
static unsigned long long cap_bytes;

static void datafeed(const struct sr_dev_inst *d, const struct sr_datafeed_packet *p, void *u)
{
    (void) d; (void) u;
    if (p->type == SR_DF_LOGIC) {
        const struct sr_datafeed_logic *l = p->payload;
        if (l->unitsize == 2) {
            fwrite(l->data, 1, l->length, cap_file);
        } else {                                   /* widen or narrow to 16 bit */
            const uint8_t *b = l->data;
            for (uint64_t i = 0; i + l->unitsize <= l->length; i += l->unitsize) {
                uint16_t w = b[i] | (l->unitsize > 1 ? (uint16_t) b[i + 1] << 8 : 0);
                fwrite(&w, 2, 1, cap_file);
            }
        }
        cap_bytes += l->length;
    } else if (p->type == SR_DF_END) {
        cap_running = 0;
    }
}

static void pump(long ms)                          /* wait while serving the capture */
{
    struct timespec t0, t;
    clock_gettime(CLOCK_MONOTONIC, &t0);
    for (;;) {
        while (g_main_context_iteration(NULL, FALSE)) { }
        clock_gettime(CLOCK_MONOTONIC, &t);
        if ((t.tv_sec - t0.tv_sec) * 1000L + (t.tv_nsec - t0.tv_nsec) / 1000000L >= ms) break;
        struct timespec nap = { 0, 200000L };
        nanosleep(&nap, NULL);
    }
}

static struct sr_channel_group *group(const char *name)
{
    for (GSList *l = sr_dev_inst_channel_groups_get(sdi); l; l = l->next) {
        struct sr_channel_group *cg = l->data;
        if (!strcmp(cg->name, name)) return cg;
    }
    fprintf(stderr, "no channel group %s\n", name);
    exit(1);
}

static void set(struct sr_channel_group *cg, uint32_t key, GVariant *v)
{
    int r = sr_config_set(sdi, cg, key, v);
    if (r != SR_OK) { fprintf(stderr, "set failed: %s\n", sr_strerror(r)); exit(1); }
}

static void stamp(const char *what)
{
    struct timespec ts;
    clock_gettime(CLOCK_REALTIME, &ts);
    struct tm tm;
    localtime_r(&ts.tv_sec, &tm);
    printf("%02d:%02d:%02d.%03ld %s\n", tm.tm_hour, tm.tm_min, tm.tm_sec, ts.tv_nsec / 1000000, what);
    fflush(stdout);
}

int main(int argc, char **argv)
{
    struct sr_context *ctx;
    if (argc < 2) { fprintf(stderr, "usage: la_pwm 1=off|1=FREQ:DUTY|2=...|wait=MS ...\n"); return 2; }
    if (sr_init(&ctx) != SR_OK) return 1;
    struct sr_dev_driver *drv = NULL;
    for (struct sr_dev_driver **d = sr_driver_list(ctx); *d; d++)
        if (!strcmp((*d)->name, "kingst-la2016")) drv = *d;
    if (!drv || sr_driver_init(ctx, drv) != SR_OK) { fprintf(stderr, "no kingst driver\n"); return 1; }
    GSList *devs = sr_driver_scan(drv, NULL);
    if (!devs) { fprintf(stderr, "logic analyser not found\n"); return 1; }
    sdi = devs->data;
    if (sr_dev_open(sdi) != SR_OK) { fprintf(stderr, "cannot open the logic analyser\n"); return 1; }

    for (int i = 1; i < argc; i++) {
        char *a = argv[i];
        if (!strncmp(a, "wait=", 5)) {
            pump(atol(a + 5));
            continue;
        }
        if (!strncmp(a, "capture=", 8)) {
            char file[512]; double rate; unsigned long long n;
            if (sscanf(a + 8, "%511[^:]:%lf:%llu", file, &rate, &n) != 3) { fprintf(stderr, "bad step %s\n", a); return 2; }
            cap_file = fopen(file, "wb");
            if (!cap_file) { perror(file); return 1; }
            set(NULL, SR_CONF_SAMPLERATE, g_variant_new_uint64((uint64_t) rate));
            set(NULL, SR_CONF_LIMIT_SAMPLES, g_variant_new_uint64(n));
            sr_session_new(ctx, &session);
            sr_session_dev_add(session, sdi);
            sr_session_datafeed_callback_add(session, datafeed, NULL);
            cap_running = 1;
            if (sr_session_start(session) != SR_OK) { fprintf(stderr, "capture start failed\n"); return 1; }
            stamp(a);
            continue;
        }
        if ((a[0] != '1' && a[0] != '2') || a[1] != '=') { fprintf(stderr, "bad step %s\n", a); return 2; }
        struct sr_channel_group *cg = group(a[0] == '1' ? "PWM1" : "PWM2");
        if (!strcmp(a + 2, "off")) {
            set(cg, SR_CONF_ENABLED, g_variant_new_boolean(FALSE));
        } else {
            double f, d;
            if (sscanf(a + 2, "%lf:%lf", &f, &d) != 2) { fprintf(stderr, "bad step %s\n", a); return 2; }
            set(cg, SR_CONF_OUTPUT_FREQUENCY, g_variant_new_double(f));
            set(cg, SR_CONF_DUTY_CYCLE, g_variant_new_double(d));
            set(cg, SR_CONF_ENABLED, g_variant_new_boolean(TRUE));
        }
        stamp(a);
    }
    if (session) {
        while (cap_running) pump(20);
        sr_session_stop(session);
        fclose(cap_file);
        char msg[64];
        snprintf(msg, sizeof msg, "capture complete, %llu bytes", cap_bytes);
        stamp(msg);
    }
    sr_dev_close(sdi);
    sr_exit(ctx);
    return 0;
}
