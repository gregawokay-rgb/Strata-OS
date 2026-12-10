#ifndef SOUND_H
#define SOUND_H

void sound_play_tone(unsigned int frequency, unsigned int duration_ms);
void sound_play_startup_chime(void);
void sound_play_error_beep(void);

#endif
