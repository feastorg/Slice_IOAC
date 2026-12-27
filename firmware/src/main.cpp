// Slice_IOAC: a sketch for the bench, for steps 10 to 15 of docs/testing.md.
//
// Serial, 115200 baud, single characters:
//   a        both analog outputs on, at 0 V
//   0, 5, 9  both at 0, 5 or 10 V; 5 and 9 only after a
//   1, 2     digital output 1 or 2 on
//   x        everything off, at any time, and the only way off for 1 and 2
// Every second, and after each of these, it prints the pins, the ADC's eight codes and
// what is on, and STOP or NO 12V while that keeps everything off:
//   D2=1 A2=1 A3=1 A6=467 CH0-7=0 0 0 0 2560 2560 2560 2560 AO=4000 DO=1 0
#include <Arduino.h>
#include <SPI.h>
#include <avr/wdt.h>
#include <bread_slice_core.h>
#include <bsc_status_led.h>

static const uint8_t ESTOP_PIN = 2;
static const uint8_t AO_EN = 8;    // HIGH takes the DAC out of shutdown
static const uint8_t DAC_CS = 9;   // U4, MCP4922
static const uint8_t ADC_CS = 10;  // U3, ADS7844
static const uint8_t DO2_ON = A0;
static const uint8_t DO1_ON = A1;
static const uint8_t DI2 = A2;
static const uint8_t DI1 = A3;

// A6 at 12 V is about 467 counts; outside these the 12 V is missing (README, Safe state).
static const int BUS_MIN = 330, BUS_MAX = 650;
// In a stop AO_EN, DO1_ON and DO2_ON stay as they are for this long, to show what the
// hardware does alone.
static const unsigned long PROOF_MS = 500;
static const unsigned long REFRESH_MS = 10;
static const unsigned long PRINT_MS = 1000;
static const unsigned long RX_IDLE_MS = 100;

static bsc::EStop estop(ESTOP_PIN, bsc::EStop::NoPullUp);
static bsc::StatusLed statusLed;
static volatile bool stopEdge = false; // D2 has changed since the last pass
static uint16_t aoCode = 0;

static void enablesOff()
{
    digitalWrite(AO_EN, LOW);
    digitalWrite(DO1_ON, LOW);
    digitalWrite(DO2_ON, LOW);
}

// The hardware holds the outputs off only as long as the stop lasts, and that can be
// shorter than a pass. So the end of the stop switches them off here, not in loop().
static void onStopChange()
{
    stopEdge = true;
    if (digitalRead(ESTOP_PIN) == HIGH)
        enablesOff();
}

static void sendDac(uint16_t word)
{
    digitalWrite(DAC_CS, LOW);
    SPI.transfer16(word);
    digitalWrite(DAC_CS, HIGH);
}

// Channels A and B: 1x gain, unbuffered, active. 2.5 mV per step at the terminal.
static void writeDac(uint16_t code)
{
    sendDac(0x3000 | code);
    sendDac(0xB000 | code);
}

static void allOff()
{
    writeDac(0);
    enablesOff();
}

// One channel against COM, 24 clocks. The address bits are not in the channels' order
// (ADS7844 datasheet, table I).
static uint16_t readAdc(uint8_t ch)
{
    const uint8_t address = (ch & 1) << 2 | ch >> 2 << 1 | (ch >> 1 & 1);
    digitalWrite(ADC_CS, LOW);
    SPI.transfer(0x84 | address << 4);
    const uint16_t code = SPI.transfer16(0) >> 3 & 0xFFF;
    digitalWrite(ADC_CS, HIGH);
    return code;
}

static int convert(uint8_t mux)
{
    ADMUX = _BV(REFS0) | mux; // against +5V
    ADCSRA |= _BV(ADSC);
    while (ADCSRA & _BV(ADSC))
    {
    }
    return ADC;
}

// The 0 V channel before each reading takes the charge out of the sampling capacitor, so
// that a pin with an open joint does not read as a good bus.
static int readBus()
{
    int counts = 0;
    for (uint8_t i = 0; i < 4; i++)
    {
        convert(0x0F);
        counts = convert(6);
    }
    return counts;
}

// Not if a stop has come since the pass began. One that comes later is seen by
// onStopChange() as soon as interrupts are on again.
static void switchOn(uint8_t pin)
{
    noInterrupts();
    if (!stopEdge)
        digitalWrite(pin, HIGH);
    interrupts();
}

static void command(char c)
{
    switch (c)
    {
    case 'a':
        // What the DAC holds is not known after a reset or a stop.
        aoCode = 0;
        writeDac(0);
        switchOn(AO_EN);
        break;
    case '0':
        aoCode = 0;
        writeDac(0);
        break;
    case '5':
    case '9':
        // With AO_EN LOW a write alone may wake the DAC (README, Safe state).
        if (digitalRead(AO_EN) == HIGH)
        {
            aoCode = c == '5' ? 2000 : 4000;
            writeDac(aoCode);
        }
        break;
    case '1':
        switchOn(DO1_ON);
        break;
    case '2':
        switchOn(DO2_ON);
        break;
    case 'x':
        allOff();
        break;
    }
}

// The line that goes out, as far as the transmit buffer has room, so printing never waits.
static struct Line : Print
{
    char text[112];
    uint8_t len = 0, sent = 0;
    using Print::write;
    size_t write(uint8_t c) override
    {
        if (len == sizeof text)
            return 0;
        text[len++] = c;
        return 1;
    }
} line;

static void formatState(int bus, bool stopped, bool busOk)
{
    line.len = line.sent = 0;
    line.print(F("D2="));
    line.print(digitalRead(ESTOP_PIN));
    line.print(F(" A2="));
    line.print(digitalRead(DI2));
    line.print(F(" A3="));
    line.print(digitalRead(DI1));
    line.print(F(" A6="));
    line.print(bus);
    line.print(F(" CH0-7="));
    for (uint8_t ch = 0; ch < 8; ch++)
    {
        line.print(readAdc(ch));
        line.print(' ');
    }
    line.print(F("AO="));
    if (digitalRead(AO_EN) == HIGH)
        line.print(aoCode);
    else
        line.print(F("off"));
    line.print(F(" DO="));
    line.print(digitalRead(DO1_ON));
    line.print(' ');
    line.print(digitalRead(DO2_ON));
    if (stopped)
        line.print(F(" STOP"));
    if (!busOk)
        line.print(F(" NO 12V"));
    line.println();
}

static void outputAt(uint8_t pin, uint8_t level)
{
    digitalWrite(pin, level);
    pinMode(pin, OUTPUT);
}

void setup()
{
    // The flag of a watchdog reset keeps the watchdog on, at 16 ms, whatever
    // wdt_disable() does. Without a bootloader nothing else clears it.
    MCUSR = 0;
    wdt_disable();
    outputAt(AO_EN, LOW);
    outputAt(DO1_ON, LOW);
    outputAt(DO2_ON, LOW);
    outputAt(DAC_CS, HIGH);
    outputAt(ADC_CS, HIGH);
    pinMode(DI1, INPUT);
    pinMode(DI2, INPUT);
    estop.begin();
    statusLed.begin();
    statusLed.set(bsc::StatusLed::Boot);
    SPI.begin();
    SPI.beginTransaction(SPISettings(1000000, MSBFIRST, SPI_MODE0)); // for good: both chips take it
    Serial.begin(115200);
    bsc::bootWait(estop, 1000, [](bsc::EStop::Event) {}); // nothing is on yet
    attachInterrupt(digitalPinToInterrupt(ESTOP_PIN), onStopChange, CHANGE);
    wdt_enable(WDTO_1S);
}

void loop()
{
    wdt_reset();
    const unsigned long now = millis();

    noInterrupts();
    const bool edge = stopEdge;
    stopEdge = false;
    interrupts();
    const bsc::EStop::Event event = estop.update(edge || digitalRead(ESTOP_PIN) == LOW, now);
    static unsigned long stopAt = 0;
    static bool proof = false; // a stop has come, and the enables are still as they were
    if (event == bsc::EStop::Pressed)
    {
        stopAt = now;
        proof = true;
    }
    if (proof && (digitalRead(ESTOP_PIN) == HIGH || now - stopAt >= PROOF_MS))
    {
        proof = false;
        allOff();
    }

    const int bus = readBus();
    const bool busOk = bus >= BUS_MIN && bus <= BUS_MAX;
    if (!busOk)
        allOff();

    const bool stopped = estop.asserted();
    statusLed.set(bsc::StatusLed::stateFor(stopped, !busOk));

    static unsigned long lastPrint = 0, lastRx = 0;
    static bool wasHeld = true; // so that nothing sent before the start counts
    static bool flood = false;
    const bool held = stopped || !busOk;
    int n = Serial.available();
    // A full buffer may have lost an x.
    if (n >= SERIAL_RX_BUFFER_SIZE - 1)
    {
        allOff();
        flood = true;
    }
    if (n)
        lastRx = now;
    else if (now - lastRx >= RX_IDLE_MS)
        flood = false;
    // What came before the end of a stop, of a gap in the 12 V or of a flood switches
    // nothing on, whether it has been read or not. Only what switches off counts.
    if (held || wasHeld || flood)
    {
        while (n--)
        {
            const char c = Serial.read();
            if (c == 'x' || c == '0')
                allOff();
        }
    }
    else if (n)
    {
        const char c = Serial.read(); // one a pass
        if (c != '\r' && c != '\n')
        {
            command(c);
            lastPrint = now - PRINT_MS;
        }
    }
    wasHeld = held;

    // A glitch on the stop line can spoil a write (README, Safe state). None during a stop:
    // that is for the hardware alone.
    static unsigned long lastWrite = 0;
    if (!stopped && now - lastWrite >= REFRESH_MS)
    {
        lastWrite = now;
        // Not the code with AO_EN LOW: a write alone may wake the DAC.
        writeDac(digitalRead(AO_EN) == HIGH ? aoCode : 0);
    }

    if (line.sent == line.len && now - lastPrint >= PRINT_MS)
    {
        lastPrint = now;
        formatState(bus, stopped, busOk);
    }
    for (int room = Serial.availableForWrite(); room > 0 && line.sent < line.len; room--)
        Serial.write(line.text[line.sent++]);
}
