// Vampire — squelette de firmware : analyseur logique 4 voies (protocole SUMP/OLS) pour RP2350.
// ATTENTION : non compile et non teste ici. Point de depart a valider sur la carte.
//
// Voies : D0..D3 = GP2..GP5. Declenchement : pas encore implemente (capture immediate).

#include <stdio.h>
#include <string.h>
#include "pico/stdlib.h"
#include "pico/stdio_usb.h"
#include "hardware/clocks.h"
#include "hardware/dma.h"
#include "hardware/pio.h"
#include "hardware/vreg.h"
#include "capture.pio.h"
#include "display.h"

#define PIN_BASE       2
#define SYSCLK_KHZ     200000u        // 200 MHz (overclock modere) : tout diviseur SUMP donne un diviseur PIO entier
#define SUMP_CLOCK_HZ  100000000u     // horloge de reference du protocole SUMP/OLS
#define BUF_WORDS      (64 * 1024)    // 256 Ko de RAM
#define BUF_SAMPLES    (BUF_WORDS * 8u)  // 8 echantillons de 4 bits par mot
#define SUMP_REVERSE   1              // SUMP envoie l'echantillon le plus recent en premier : a verifier avec sigrok

static uint32_t buf[BUF_WORDS];
static uint32_t sump_divider = 99;    // 1 MHz par defaut
static uint32_t n_samples    = 1024;

static PIO  cap_pio = pio0;
static uint cap_sm  = 0;
static uint cap_offset;

// ---------- Capture PIO + DMA ----------

static void capture(void) {
    uint32_t n_words = (n_samples + 7) / 8;
    float div = (float)clock_get_hz(clk_sys) * (float)(sump_divider + 1) / (float)SUMP_CLOCK_HZ;
    if (div < 1.0f) div = 1.0f;
    if (div > 65535.0f) div = 65535.0f;

    pio_sm_set_enabled(cap_pio, cap_sm, false);
    pio_sm_clear_fifos(cap_pio, cap_sm);
    pio_sm_restart(cap_pio, cap_sm);
    pio_sm_set_clkdiv(cap_pio, cap_sm, div);
    pio_sm_exec(cap_pio, cap_sm, pio_encode_jmp(cap_offset));

    int ch = dma_claim_unused_channel(true);
    dma_channel_config c = dma_channel_get_default_config(ch);
    channel_config_set_transfer_data_size(&c, DMA_SIZE_32);
    channel_config_set_read_increment(&c, false);
    channel_config_set_write_increment(&c, true);
    channel_config_set_dreq(&c, pio_get_dreq(cap_pio, cap_sm, false));
    dma_channel_configure(ch, &c, buf, &cap_pio->rxf[cap_sm], n_words, true);

    pio_sm_set_enabled(cap_pio, cap_sm, true);
    dma_channel_wait_for_finish_blocking(ch);
    pio_sm_set_enabled(cap_pio, cap_sm, false);
    dma_channel_unclaim(ch);
}

// ---------- Sortie USB (1 octet par echantillon, 4 bits utiles) ----------

static void send_samples(uint32_t n) {
    uint8_t chunk[256];
    uint32_t k = 0;
#if SUMP_REVERSE
    for (uint32_t i = n; i-- > 0;) {
#else
    for (uint32_t i = 0; i < n; i++) {
#endif
        chunk[k++] = (buf[i >> 3] >> ((i & 7) * 4)) & 0x0F;
        if (k == sizeof chunk) {
            stdio_put_string((const char *)chunk, (int)k, false, false);
            k = 0;
        }
    }
    if (k) stdio_put_string((const char *)chunk, (int)k, false, false);
    stdio_flush();
}

// ---------- Protocole SUMP ----------

static int put32be(uint8_t *p, uint32_t v) {
    p[0] = v >> 24; p[1] = v >> 16; p[2] = v >> 8; p[3] = v;
    return 4;
}

static void send_metadata(void) {
    uint8_t m[64];
    int n = 0;
    m[n++] = 0x01; memcpy(&m[n], "Vampire", 8); n += 8;        // nom (chaine terminee par 0)
    m[n++] = 0x20; n += put32be(&m[n], 4);                      // nombre de voies
    m[n++] = 0x21; n += put32be(&m[n], BUF_SAMPLES);            // memoire d'echantillons
    m[n++] = 0x23; n += put32be(&m[n], 100000000u);             // frequence max
    m[n++] = 0x24; n += put32be(&m[n], 2);                      // version du protocole
    m[n++] = 0x40; m[n++] = 4;                                  // voies (forme courte)
    m[n++] = 0x41; m[n++] = 2;                                  // protocole (forme courte)
    m[n++] = 0x00;                                              // fin
    stdio_put_string((const char *)m, n, false, false);
    stdio_flush();
}

static void run(void) {
    display_status("CAPTURE", "en cours", n_samples);
    capture();
    send_samples(n_samples);
    display_status("VAMPIRE", "pret", n_samples);
}

static void handle_command(int cmd) {
    if (cmd < 0x80) {
        switch (cmd) {
            case 0x00: break;                                   // reset
            case 0x01: run(); break;                            // lancer la capture
            case 0x02: stdio_put_string("1ALS", 4, false, false); stdio_flush(); break;
            case 0x04: send_metadata(); break;
            default: break;                                     // XON/XOFF et autres : ignores
        }
        return;
    }

    uint8_t a[4];
    for (int i = 0; i < 4; i++) {
        int c = getchar_timeout_us(100000);
        if (c == PICO_ERROR_TIMEOUT) return;
        a[i] = (uint8_t)c;
    }
    switch (cmd) {
        case 0x80:                                              // diviseur (3 octets, petit-boutiste)
            sump_divider = a[0] | (a[1] << 8) | (a[2] << 16);
            break;
        case 0x81: {                                            // nombre d'echantillons = (valeur + 1) * 4
            uint32_t rc = a[0] | (a[1] << 8);
            n_samples = (rc + 1) * 4;
            if (n_samples > BUF_SAMPLES) n_samples = BUF_SAMPLES;
            break;
        }
        case 0x82: break;                                       // drapeaux : ignores
        default: break;                                         // 0xC0..0xCF declenchements : TODO
    }
}

int main(void) {
    vreg_set_voltage(VREG_VOLTAGE_1_15);
    sleep_ms(10);
    set_sys_clock_khz(SYSCLK_KHZ, true);

    stdio_init_all();
    stdio_set_translate_crlf(&stdio_usb, false);   // flux binaire : pas de conversion CR/LF

    display_init();
    display_status("VAMPIRE", "pret", 0);

    cap_offset = pio_add_program(cap_pio, &capture_program);
    capture_program_init(cap_pio, cap_sm, cap_offset, PIN_BASE);

    while (true) {
        int c = getchar_timeout_us(1000);
        if (c == PICO_ERROR_TIMEOUT) continue;
        handle_command(c);
    }
}
