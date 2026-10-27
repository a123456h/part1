// HC-05 as MASTER: connect to an HC-06 (or a slave HC-05) automatically and chat.
// The Engineering Projects - www.TheEngineeringProjects.com
//
// Wiring:  HC-05 VCC -> 5V   GND -> GND   TXD -> D8   RXD -> D9   EN -> D7   STATE -> D12
// At start-up the sketch pulls EN high (AT command mode at the data speed, 9600), makes the
// HC-05 a master bound to the slave's address, restarts it with AT+RESET and releases EN.
// The master then connects by itself (both need the same PIN, 1234 by default) and STATE goes
// high. Type a line in the Serial Monitor and press Enter to send it to the slave. Lines that
// start with AT go to your own HC-05 instead ("mini" AT mode: EN high for the command, e.g.
// AT+STATE?, AT+ROLE?, AT+ADDR?) and its reply is printed; the link stays up.
// Serial Monitor: 9600 baud, "Newline" or "Both NL & CR". The demo's TEP Serial Monitor has
// quick buttons Hello, AT+STATE?, AT+ROLE? and AT+ADDR?.
// v1.1: typed characters are no longer echoed one by one (the monitor shows what you send);
// each line is confirmed with "Sent: ..." or "Command: ...".

// Keep STATE off D10: digitalRead(10) switches off the PWM of pin 10 by rewriting a Timer1
// register that AltSoftSerial changes for every bit it sends, so reading D10 while it transmits
// corrupts the outgoing bytes (a real-hardware issue too). D12 has no timer.

#include <AltSoftSerial.h>

AltSoftSerial BT;                      // RX = D8 (from HC-05 TXD), TX = D9 (to HC-05 RXD)
const byte EN_PIN = 7;                 // HIGH = AT commands
const byte STATE_PIN = 12;             // HIGH while connected (not D10: see above)
const char SLAVE_ADDRESS[] = "98d3,51,f5a3c1";   // the HC-06's address (AT+ADDR? on the slave; Proteus: its BTADDR property)

char line[64];
byte lineLength = 0;
bool atLineStart = true, connectedBefore = false;

// Send one AT command (EN must be HIGH) and print the module's reply.
void sendCommand(const char* text) {
  BT.print(text);
  BT.print(F("\r\n"));                 // an HC-05 needs CR LF after each command
  unsigned long start = millis();
  while (millis() - start < 300) {
    while (BT.available()) Serial.write(BT.read());
  }
}

void command(const __FlashStringHelper* text, const char* argument = nullptr) {
  char buffer[48];
  strncpy_P(buffer, (const char*)text, sizeof(buffer) - 1);
  buffer[sizeof(buffer) - 1] = '\0';
  if (argument) strncat(buffer, argument, sizeof(buffer) - strlen(buffer) - 1);
  Serial.print(F("> "));
  Serial.println(buffer);
  sendCommand(buffer);
}

void setup() {
  Serial.begin(9600);
  BT.begin(9600);
  pinMode(EN_PIN, OUTPUT);
  pinMode(STATE_PIN, INPUT);
  delay(700);                          // let the module start in data mode
  digitalWrite(EN_PIN, HIGH);          // AT mode at 9600
  delay(100);
  Serial.println(F("HC-05 master set-up:"));
  command(F("AT"));
  command(F("AT+ROLE=1"));             // master
  command(F("AT+CMODE=0"));            // connect only to the BIND address
  command(F("AT+BIND="), SLAVE_ADDRESS);
  command(F("AT+RESET"));              // the new role applies after a restart
  digitalWrite(EN_PIN, LOW);           // restart in data mode
  Serial.println(F("Searching for the slave..."));
}

void loop() {
  const bool connected = digitalRead(STATE_PIN);
  if (connected != connectedBefore) {
    connectedBefore = connected;
    Serial.println(connected ? F("Connected - type a line and press Enter (lines starting with AT go to this HC-05)") : F("Disconnected"));
  }
  // Text from the other module
  while (BT.available()) {
    char c = BT.read();
    if (atLineStart && c != '\r' && c != '\n') Serial.print(F("Received: "));
    Serial.write(c);
    atLineStart = (c == '\n');
  }
  // Text typed on this side
  while (Serial.available()) {
    char c = Serial.read();
    if (c != '\r' && c != '\n') {
      if (lineLength < sizeof(line) - 1) line[lineLength++] = c;
      continue;
    }
    if (lineLength == 0) continue;     // second half of CR LF, or an empty line
    line[lineLength] = '\0';
    if (line[0] == 'A' && line[1] == 'T') {
      Serial.print(F("Command: "));
      Serial.println(line);
      digitalWrite(EN_PIN, HIGH);      // mini AT mode at the data speed
      delay(50);
      sendCommand(line);
      digitalWrite(EN_PIN, LOW);       // back to data mode
      delay(50);
    } else {
      BT.print(line);
      BT.print(F("\r\n"));
      Serial.print(F("Sent: "));
      Serial.println(line);
    }
    lineLength = 0;
  }
}
