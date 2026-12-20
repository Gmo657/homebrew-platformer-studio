/* PC (sans fenêtre) : pas de sortie audio. */
#include "ps.h"
bool audio_out_init(void) { return false; }
void audio_out_update(void) {}
void audio_out_exit(void) {}
