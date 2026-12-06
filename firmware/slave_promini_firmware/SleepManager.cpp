#include "SleepManager.h"
#include <avr/sleep.h>
#include <avr/power.h>
#include <avr/interrupt.h>
#include "SlaveConfig.h"

volatile bool SleepManager::_wakeRequested = false;
static SleepManager *activeSleepManager = 0;

SleepManager::SleepManager(MasterLink &link, OutputController &outputs, uint8_t wakePin)
    : _link(link), _outputs(outputs), _wakePin(wakePin), _sleeping(false) {
    activeSleepManager = this;
}

void SleepManager::wakeISR() {
    _wakeRequested = true;
    if (activeSleepManager)
        detachInterrupt(digitalPinToInterrupt(SOFTWARE_TX_PIN));
}

bool SleepManager::isSleeping() const { return _sleeping; }

void SleepManager::enterSleep() {
    if (_sleeping) return;
    _sleeping = true;

    digitalWrite(LED_PIN, LOW);
    _outputs.setRelay2(false);
    _outputs.setRelay3(false);

    _link.flushTransmit();
    _link.stop();

    pinMode(_wakePin, INPUT_PULLUP);
    _wakeRequested = false;
    EIFR = bit(INTF0);
    attachInterrupt(digitalPinToInterrupt(_wakePin), wakeISR, LOW);

    power_adc_disable();
    power_spi_disable();
    power_twi_disable();
    power_timer0_disable();
    power_timer1_disable();
    power_timer2_disable();
    power_usart0_disable();

    set_sleep_mode(SLEEP_MODE_PWR_DOWN);
    cli();
    sleep_enable();

    if (!_wakeRequested && digitalRead(_wakePin) == HIGH) {
        sleep_bod_disable();
        sei();
        sleep_cpu();
    } else {
        sei();
    }

    // Execution resumes here after the Master's wake pulse.
    sleep_disable();
    power_all_enable();
    detachInterrupt(digitalPinToInterrupt(_wakePin));

    while (digitalRead(_wakePin) == LOW) {
        // Wait until Master releases the wake line.
    }

    delay(10);
    void (*resetFunc)(void) = 0;
    resetFunc();
}
