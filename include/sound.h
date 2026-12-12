#ifndef SOUND_H
#define SOUND_H

void sound_play_tone(unsigned int frequency, unsigned int duration_ms);
void sound_play_startup_chime(void);
void sound_play_error_beep(void);

void sound_play_click(void);
void sound_play_notify(void);
void sound_play_melody(const unsigned int *freqs, const unsigned int *durations_ms, int count);


void sound_set_muted(int muted);
int sound_is_muted(void);
int sound_toggle_mute(void);
void sound_set_volume(int percent);
int sound_get_volume(void);

#endif
