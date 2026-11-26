#include "display.h"

// TODO : integrer le pilote LCD de la demo Waveshare (verifier les broches SPI/CS/DC/RST/BL
// dans leur documentation, je ne les code pas en dur ici).

void display_init(void) {
}

void display_status(const char *line1, const char *line2, uint32_t value) {
    (void)line1;
    (void)line2;
    (void)value;
}
