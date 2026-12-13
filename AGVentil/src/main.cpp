#include <Arduino.h>

// initial code by Claude AI
// supplemented and customized by Eric Hardy

/*
 * Arduino Uno (ATmega328P)
 * Cycle: sleep 10mn -> fan ON 5 min -> sleep 10mn -> ...
 * Wake-up by the watchdog timer (about every 8 s).
 */
#include <avr/interrupt.h>
#include <avr/sleep.h>
#include <avr/wdt.h>

// ----- Settings -----
// const uint8_t FAN_PIN = 8; // to the MOSFET gate
const uint8_t FAN_PIN_PWM = 9; // to the MOSFET gate for PWM

// #define TESTING

#ifdef TESTING
const unsigned long SLEEP_DURATION_MS = 10UL * 1000UL; // 15 s
const unsigned long FAN_DURATION_MS = 10UL * 1000UL;   // 15 sec.
#else
const unsigned long SLEEP_DURATION_MS = 10UL * 60UL * 1000UL; // 10 mn, actually, a little bit more
const unsigned long FAN_DURATION_MS = 5UL * 60UL * 1000UL;   // 5 minutes
#endif

// Actual duration of one watchdog cycle (nominal 8000 ms, poor accuracy).
// Calibration: new value = 8000 x (measured duration / desired duration)
const unsigned long WDT_PERIOD_MS = 8000UL;

volatile bool watchdogWakeUp = false;

ISR(WDT_vect) { watchdogWakeUp = true; }

// Watchdog in interrupt-only mode (no reset), 8 s period
void startWatchdog() {
  cli();
  wdt_reset();
  MCUSR &= ~_BV(WDRF);
  WDTCSR = _BV(WDCE) | _BV(WDE);              // enable configuration changes
  WDTCSR = _BV(WDIE) | _BV(WDP3) | _BV(WDP0); // interrupt, 8 s
  sei();
}

void sleepFor(unsigned long durationMs) {
  // Number of watchdog cycles, rounded to nearest (450 for 1 h)
  unsigned long cycleCount = (durationMs + WDT_PERIOD_MS / 2) / WDT_PERIOD_MS;

  uint8_t savedADC = ADCSRA;
  ADCSRA = 0; // turn off the ADC

  set_sleep_mode(SLEEP_MODE_PWR_DOWN); // deepest sleep mode
  startWatchdog();

  for (unsigned long i = 0; i < cycleCount; i++) {
    watchdogWakeUp = false;
    while (!watchdogWakeUp) {
      cli();
      sleep_enable();
      sleep_bod_disable(); // turn off brown-out detector
      sei();
      sleep_cpu(); // the CPU sleeps here
      sleep_disable();
    }
  }

  wdt_disable();
  ADCSRA = savedADC;
}

// durationMN : Minutes
// MotorOn : at full speed.
// Start-up time and shutdown time are not taken into account.
void motorOn(unsigned long durationMS) {
  int i;
  for (i = 80; i < 256; i++) {
    analogWrite(FAN_PIN_PWM, i);
    delay(50);
  }
  delay(durationMS);
  for (i = 255; i > 0; i--) {
    analogWrite(FAN_PIN_PWM, i);
    delay(50);
  }
}

void setup() {
  /*
  delay(500);
  pinMode(FAN_PIN, OUTPUT);
  digitalWrite(FAN_PIN, LOW);
  delay(500);
  */
  pinMode(FAN_PIN_PWM, OUTPUT);
  analogWrite(FAN_PIN_PWM, 0);
  delay(500);

  // startup procedure
  motorOn(5000); // test motor for 15 sec.
  delay(5000);   // pause for 15 sec.
  motorOn(5000); // test motor AGAIN for 15 sec.
  delay(15000);   // pause for 15 sec. before start for real life !
}

void loop() {
  motorOn(FAN_DURATION_MS);
  sleepFor(SLEEP_DURATION_MS);
}