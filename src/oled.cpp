#include "oled.h"

#ifdef ENABLE_OLED
#include <Adafruit_SSD1306.h>
#include <Wire.h>
#include <string.h>

#include "config.h"
#include "oled_panel.h"
#include "rover_status.h"

namespace {
Adafruit_SSD1306 display(config::kOled72x40 ? panel72x40::kWidth : 128,
                         config::kOled72x40 ? panel72x40::kHeight : 64, &Wire, -1);
bool ready = false;
BleStatusOverlay bleOverlay;

void drawFixLabel(const char* label, int y) {
  display.setTextSize(2);
  display.setCursor(0, y);
  const char* warning = strstr(label, " (!)");
  if (warning == nullptr) {
    display.print(label);
    return;
  }
  for (const char* p = label; p < warning; ++p) display.write(*p);
  display.setCursor(display.getCursorX(), y + 4);
  display.setTextSize(1);
  display.print(warning);
}

void drawAccuracy(const char* axis, int x, int y, bool haveAccuracy, float meters) {
  display.setTextSize(1);
  // The default font lacks Greek delta, so draw its outline.
  display.drawTriangle(x, y + 6, x + 2, y, x + 4, y + 6, SSD1306_WHITE);
  display.setCursor(x + 6, y);
  display.print(axis);
  display.print(' ');
  if (!haveAccuracy) {
    display.print("N/A");
    return;
  }
  char accuracy[24];
  formatAccuracy(accuracy, sizeof(accuracy), meters);
  display.print(accuracy);
}
}

void startOled() {
  if (!Wire.begin(config::kOledSdaPin, config::kOledSclPin)) return;
  Wire.setTimeOut(5);
  Wire.beginTransmission(config::kOledAddress);
  if (Wire.endTransmission() != 0) return;
  ready = display.begin(SSD1306_SWITCHCAPVCC, config::kOledAddress, false, false);
  if (!ready) return;
  if constexpr (config::kOled72x40) {
    for (const uint8_t command : panel72x40::kInitCommands) display.ssd1306_command(command);
    Wire.setClock(panel72x40::kI2cClockHz);
  }
  display.setTextColor(SSD1306_WHITE);
  display.setTextWrap(false);
  updateOled("NO GGA", false, false, 0, 0, "TIME N/A");
}

void updateOled(const char* fixLabel, bool connected, bool haveAccuracy,
                float horizontalAccuracy, float verticalAccuracy, const char* utcDateTime) {
  if (!ready) return;
  // Stop updates after a disconnect instead of repeating failed frame transfers.
  Wire.beginTransmission(config::kOledAddress);
  if (Wire.endTransmission() != 0) {
    ready = false;
    return;
  }
  display.clearDisplay();
  const char* bleLabel = bleOverlay.update(connected, millis());

  if constexpr (config::kOled72x40) {
    drawFixLabel(compactFixLabel(fixLabel), 0);
    if (bleLabel != nullptr) {
      // "BLE DOWN" is too wide in double size, so only the state is double size.
      display.setTextSize(1);
      display.setCursor(0, 20);
      display.print("BLE");
      display.setTextSize(2);
      display.setCursor(22, 16);
      display.print(bleLabel + strlen("BLE "));
    } else {
      drawAccuracy("H", 0, 16, haveAccuracy, horizontalAccuracy);
      drawAccuracy("V", 0, 24, haveAccuracy, verticalAccuracy);
    }
    display.setTextSize(1);
    display.setCursor(0, 33);
    display.print(compactTimeLabel(utcDateTime));
    // The library sends frames from column 0, so send this panel's frame separately.
    panel72x40::sendFrame(Wire, config::kOledAddress, display.getBuffer());
    return;
  }

  drawFixLabel(fixLabel, 8);
  display.setTextSize(1);
  display.setCursor(0, 36);
  display.print(utcDateTime);
  if (bleLabel != nullptr) {
    display.setTextSize(2);
    display.setCursor(0, 48);
    display.print(bleLabel);
  } else {
    drawAccuracy("H", 0, 56, haveAccuracy, horizontalAccuracy);
    drawAccuracy("V", 64, 56, haveAccuracy, verticalAccuracy);
  }
  display.display();
}
#endif
