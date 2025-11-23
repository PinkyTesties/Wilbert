/*
 * The "Wilbert" Work Tracker
 * Built for Arduino Leonardo

 * Designed to count pallets and cages worked and offer fun rewards / feedback to incentivise productivity. Data is saved to EEPROM so that data is not lost when turned off.
 * 
 * Wilbert: Working Intelligent Little Buddy Employed for Recording Totals
 *
 * Tyler Costa 23/11/25
 *
 */

#include <Arduboy2.h>
#include <ArduboyTones.h>
#include <EEPROM.h>

// Installed packages
Arduboy2 arduboy;
ArduboyTones sound(arduboy.audio.enabled);

// Celebration messages for pallets worked
const char* palletMessages[] = {
  "Yay!",
  "PALLET!",
  "WOOO!",
  "CONGRATS!",
  "BOOM!",
  "YIPPEE!",
  "GOOD JOB!",
  "THANK YOU!",
  "NICE!",
  "FUCK YEAH!"
};

const uint8_t PALLET_MSG_COUNT = 10;
char currentPalletMsg[20];

// Screen titles/headers
const char TITLE[]   = "the warehouse";
const char HEADING[] = "Wilbert: Work Tracker";

// Logo dimensions
const uint8_t LOGO_W = 16;
const uint8_t LOGO_H = 13;

const uint8_t BOX_LEFT_TRIM = 3;
const uint8_t BOX_PAD       = 1;

// EEPROM Save Structure
struct SaveData {
  int16_t cages;
  int16_t pallets;
  uint8_t signature;     // 0x42 = valid save
};

enum ConfirmMode {
  CONFIRM_NONE,
  CONFIRM_CLEAR_CAGES,
  CONFIRM_CLEAR_PALLETS
};

ConfirmMode confirmState = CONFIRM_NONE;

const int EEPROM_ADDR = 0;

// Work tracker counters
int16_t cagesCount   = 0;
int16_t palletsCount = 0;

// Daisy state
bool daisyActive = false;

// Yay overlay state (for pallets)
bool yayActive        = false;
unsigned long yayStartMs = 0;

// Daisy Bell sequence for ArduboyTones
const uint16_t DAISY_BELL[] PROGMEM = {
  NOTE_C5, 900,
  NOTE_A4, 900,
  NOTE_F4, 900,
  NOTE_C4, 900,

  NOTE_D4, 300,
  NOTE_E4, 300,
  NOTE_F4, 300,

  NOTE_D4, 675,
  NOTE_REST, 50,
  NOTE_F4, 225,

  NOTE_C4, 1400,
  NOTE_REST, 400,

  NOTE_D4, 900,
  NOTE_B4, 900,
  NOTE_A4, 900,
  NOTE_F4, 900,

  NOTE_D4, 300,
  NOTE_E4, 300,
  NOTE_F4, 300,

  NOTE_G4, 675,
  NOTE_REST, 50,
  NOTE_A4, 225,

  NOTE_G4, 1575,
  NOTE_REST, 400,
  NOTE_A4, 225,

  NOTE_B4, 300,
  NOTE_A4, 300,
  NOTE_F4, 300,

  NOTE_C5, 675,
  NOTE_REST, 50,
  NOTE_G4, 225,
  NOTE_REST, 200,

  NOTE_G4, 225,
  NOTE_F4, 1575,
  NOTE_REST, 400,
  NOTE_G4, 225,

  NOTE_A4, 675,
  NOTE_REST, 50,
  NOTE_F4, 225,
  NOTE_REST, 200,

  NOTE_D4, 675,
  NOTE_REST, 50,
  NOTE_F4, 225,
  NOTE_REST, 200,

  NOTE_D4, 225,
  NOTE_C4, 1575,
  NOTE_REST, 400,
  NOTE_C4, 225,

  NOTE_F4, 675,
  NOTE_REST, 50,
  NOTE_A4, 225,
  NOTE_REST, 200,

  NOTE_G4, 225,
  NOTE_REST, 450,

  NOTE_F4, 675,
  NOTE_REST, 50,
  NOTE_A4, 225,
  NOTE_REST, 200,

  NOTE_G4, 300,
  NOTE_A4, 300,
  NOTE_B4, 300,

  NOTE_C5, 300,
  NOTE_A4, 300,
  NOTE_F4, 300,

  NOTE_G4, 675,
  NOTE_REST, 50,
  NOTE_C4, 225,
  NOTE_REST, 200,

  NOTE_F4, 900,
  NOTE_REST, 1000,

  TONES_END
};

// EEPROM Functions
void loadCountsFromEEPROM() {
  SaveData data;
  EEPROM.get(EEPROM_ADDR, data);

  if (data.signature == 0x42) {
    cagesCount   = data.cages;
    palletsCount = data.pallets;
  } else {
    cagesCount   = 0;
    palletsCount = 0;
  }
}

void saveCountsToEEPROM() {
  SaveData data;
  data.cages     = cagesCount;
  data.pallets   = palletsCount;
  data.signature = 0x42;
  EEPROM.put(EEPROM_ADDR, data);
}

// LOGO
void drawWarehouseLogo(int x, int y)
{
  int boxX = x + (BOX_LEFT_TRIM - BOX_PAD);
  int boxW = LOGO_W - (BOX_LEFT_TRIM - (BOX_PAD * 2));

  arduboy.fillRect(boxX, y, boxW, LOGO_H, WHITE);

  for (uint8_t i = 0; i < 3; ++i) {
    arduboy.drawLine(x + 4 + i, y + LOGO_H - 3, x + LOGO_W - 9 + i, y + 3, BLACK);
    arduboy.drawLine(x + 9 + i, y + LOGO_H - 3, x + LOGO_W - 4 + i, y + 3, BLACK);
  }
}

// BEEP – will skip if song is playing
void beep()
{
  if (!sound.playing()) {
    sound.tone(NOTE_C4, 40);
  }
}

// INPUT
void handleInput()
{
  arduboy.pollButtons();

  // CONFIRMATION MODE (blocks everything else)
  if (confirmState != CONFIRM_NONE) {
    if (confirmState == CONFIRM_CLEAR_CAGES) {
      // Cages: must press A (top) again to confirm
      if (arduboy.justPressed(A_BUTTON)) {
        cagesCount = 0;
        beep();
        saveCountsToEEPROM();
        confirmState = CONFIRM_NONE;
      }
      // B cancels
      else if (arduboy.justPressed(B_BUTTON)) {
        beep();
        confirmState = CONFIRM_NONE;
      }
    }
    else if (confirmState == CONFIRM_CLEAR_PALLETS) {
      // Pallets: must press B (bottom) again to confirm
      if (arduboy.justPressed(B_BUTTON)) {
        palletsCount = 0;
        beep();
        saveCountsToEEPROM();
        confirmState = CONFIRM_NONE;
      }
      // A cancels
      else if (arduboy.justPressed(A_BUTTON)) {
        beep();
        confirmState = CONFIRM_NONE;
      }
    }

    return;  
  }

  // NORMAL MODE INPUTS

  // Cages
  if (arduboy.justPressed(UP_BUTTON)) {
    cagesCount++;
    beep();

    if (cagesCount > 0 && (cagesCount % 5 == 0) && !daisyActive) {
      sound.tones(DAISY_BELL);
      daisyActive = true;
    }
    saveCountsToEEPROM();
  }

  if (arduboy.justPressed(DOWN_BUTTON)) {
    if (cagesCount > 0) cagesCount--;
    beep();
    saveCountsToEEPROM();
  }

  // Pallets
  if (arduboy.justPressed(RIGHT_BUTTON)) {
    palletsCount++;
    beep();

    uint8_t i = random(PALLET_MSG_COUNT);
    strcpy(currentPalletMsg, palletMessages[i]);

    yayActive  = true;
    yayStartMs = millis();

    saveCountsToEEPROM();
  }

  if (arduboy.justPressed(LEFT_BUTTON)) {
    if (palletsCount > 0) palletsCount--;
    beep();
    saveCountsToEEPROM();
  }

  // RED BUTTONS INITIATE CONFIRMATION
  if (arduboy.justPressed(A_BUTTON)) {
    // First press of A: ask to clear cages
    confirmState = CONFIRM_CLEAR_CAGES;
    beep();
    return;
  }

  if (arduboy.justPressed(B_BUTTON)) {
    // First press of B: ask to clear pallets
    confirmState = CONFIRM_CLEAR_PALLETS;
    beep();
    return;
  }
}

// MAIN WORK TRACKER SCREEN
void renderMainScreen()
{
  arduboy.clear();
  arduboy.setTextSize(1);

  uint8_t textWidth  = strlen(TITLE) * 6;
  uint8_t totalWidth = textWidth + 4 + LOGO_W;

  int16_t startX     = (128 - totalWidth) / 2;
  int16_t baselineY  = 4;

  arduboy.setCursor(startX, baselineY);
  arduboy.print(TITLE);
  drawWarehouseLogo(startX + textWidth + 4, baselineY - 2);

  uint8_t headingWidth = strlen(HEADING) * 6;
  int16_t headingX     = (128 - headingWidth) / 2;

  arduboy.setCursor(headingX, 22);
  arduboy.print(HEADING);

  int16_t infoY = 32;

  arduboy.setCursor(4, infoY);
  arduboy.print("Cages: ");
  arduboy.print(cagesCount);

  arduboy.setCursor(4, infoY + 9);
  arduboy.print("Pallets: ");
  arduboy.print(palletsCount);

  arduboy.setCursor(4, infoY + 18);
  arduboy.print("Total: ");
  arduboy.print(cagesCount + palletsCount);

  arduboy.display();
}

// CONFIRM SCREEN
void renderConfirmScreen() {
  arduboy.clear();
  arduboy.setTextSize(1);

  arduboy.setCursor(10, 20);
  if (confirmState == CONFIRM_CLEAR_CAGES) {
    arduboy.print("Clear ALL cages?");
    arduboy.setCursor(10, 40);
    arduboy.print("Press button again");
  } 
  else if (confirmState == CONFIRM_CLEAR_PALLETS) {
    arduboy.print("Clear ALL pallets?");
    arduboy.setCursor(10, 40);
    arduboy.print("Press button again");
  }

  arduboy.display();
}

// SMILEY
void drawSmiley()
{
  int16_t cx = 64;
  int16_t cy = 38;
  int16_t r  = 18;

  arduboy.fillCircle(cx, cy, r, WHITE);

  arduboy.fillCircle(cx - 6, cy - 6, 2, BLACK);
  arduboy.fillCircle(cx + 6, cy - 6, 2, BLACK);

  int16_t mouthBaseY = cy + 4;
  for (int8_t x = -8; x <= 8; x++) {
    int8_t yOffset = (8 - abs(x)) / 2;
    int16_t y = mouthBaseY + yOffset;
    arduboy.drawPixel(cx + x, y, BLACK);
  }
}

// SMILEY SCREEN (For when Daisy Bell plays)
void renderSmileyScreen()
{
  arduboy.clear();
  arduboy.setTextSize(1);

  uint8_t textWidth  = strlen(TITLE) * 6;
  uint8_t totalWidth = textWidth + 4 + LOGO_W;

  int16_t startX    = (128 - totalWidth) / 2;

  arduboy.setCursor(startX, 4);
  arduboy.print(TITLE);
  drawWarehouseLogo(startX + textWidth + 4, 2);

  drawSmiley();

  arduboy.setCursor(4, 56);
  arduboy.print("Nice work! Total: ");
  arduboy.print(cagesCount + palletsCount);

  arduboy.display();
}

// YAY SCREEN
void renderYayScreen()
{
  arduboy.clear();
  arduboy.setTextSize(1);

  uint8_t textWidth  = strlen(TITLE) * 6;
  uint8_t totalWidth = textWidth + 4 + LOGO_W;

  int16_t startX    = (128 - totalWidth) / 2;

  arduboy.setCursor(startX, 4);
  arduboy.print(TITLE);
  drawWarehouseLogo(startX + textWidth + 4, 2);

  arduboy.setTextSize(2);
  uint8_t msgWidth = strlen(currentPalletMsg) * 6 * 2;
  int16_t msgX     = (128 - msgWidth) / 2;

  arduboy.setCursor(msgX, 32);
  arduboy.print(currentPalletMsg);

  arduboy.display();
}

// SETUP
void setup()
{
  arduboy.begin();
  arduboy.audio.on();
  arduboy.setFrameRate(30);

  loadCountsFromEEPROM();
}

// LOOP
void loop()
{
  if (!arduboy.nextFrame()) return;

  handleInput();

  // Always update Daisy & Yay timers
  if (daisyActive && !sound.playing()) {
    daisyActive = false;
  }

  if (yayActive && (millis() - yayStartMs >= 1000UL)) {
    yayActive = false;
  }

  // Priority: confirmation > yay > daisy > main
  if (confirmState != CONFIRM_NONE) {
    renderConfirmScreen();
  }
  else if (yayActive) {
    renderYayScreen();
  } 
  else if (daisyActive) {
    renderSmileyScreen();
  } 
  else {
    renderMainScreen();
  }
}
