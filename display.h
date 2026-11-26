#pragma once
#include <stdint.h>

// Affichage de l'ecran 1,14" (135x240) du RP2350-GEEK.
// Pour l'instant : stub vide. Brancher ici le pilote LCD de la demo Waveshare.
void display_init(void);
void display_status(const char *line1, const char *line2, uint32_t value);
