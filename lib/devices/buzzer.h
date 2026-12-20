#ifndef BUZZER_H
#define BUZZER_H

/*
 * Active 2-pin buzzer on PA9 (Arduino D8).
 *
 *   + (longer leg)  -> D8 (PA9)
 *   - (shorter leg) -> GND
 *
 * An active buzzer has its own oscillator inside: driving the pin high plays a
 * fixed tone, low turns it off.
 */

void buzzer_init(void);
void buzzer_on(void);
void buzzer_off(void);

#endif
