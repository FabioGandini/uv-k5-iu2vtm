/* Copyright 2023 fagci
 * https://github.com/fagci
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *     http://www.apache.org/licenses/LICENSE-2.0
 *
 *     Unless required by applicable law or agreed to in writing, software
 *     distributed under the License is distributed on an "AS IS" BASIS,
 *     WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 *     See the License for the specific language governing permissions and
 *     limitations under the License.
 */
#include "app/spectrum.h"

#ifdef ENABLE_SCAN_RANGES
#include "chFrScanner.h"
#endif

#include "driver/backlight.h"
#include "driver/eeprom.h"   // EEPROM_ReadBuffer()
#include "audio.h"
#include "ui/helper.h"
#ifdef ENABLE_SPECTRUM_COPY_VFO
  #include "common.h"
#endif
#include "action.h"

#define F_MAX frequencyBandTable[ARRAY_SIZE(frequencyBandTable) - 1].upper

#ifdef ENABLE_SPECTRUM_CHANNEL_SCAN
  //Idea - make this user adjustable to compensate for different antennas, frontends, conditions
  #define UHF_NOISE_FLOOR 40
  #define MAX_ATTENUATION 160
  #define ATTENUATE_STEP  10
  void ToggleScanList();
  void AutoAdjustResolution();
  void ToggleNormalizeRssi(bool on);
  void Attenuate(uint8_t amount);
#endif

#ifdef ENABLE_SPECTRUM_SHOW_CHANNEL_NAME
  void     LoadValidMemoryChannels(int latestScanListNumber);
#endif

#define RSSI_MAX_VALUE 65535

#define SQUELCH_OFF_DELAY 10

#define HISTORY_SIZE   128
#define BLACKLIST_SIZE 200

static const uint8_t modulationTypeTuneSteps[] = {100, 50, 10};

// registers saved when the spectrum starts and restored at the end
static const uint8_t savedRegs[] = {
  BK4819_REG_30, BK4819_REG_37, BK4819_REG_3D, BK4819_REG_43, BK4819_REG_47,
  BK4819_REG_48, BK4819_REG_7E, BK4819_REG_02, BK4819_REG_3F
};

static const RegisterSpec registerSpecs[] = {
    {},
    {"LNAs", BK4819_REG_13, 8, 0b11,  1},
    {"LNA",  BK4819_REG_13, 5, 0b111, 1},
    {"PGA",  BK4819_REG_13, 0, 0b111, 1},
    {"MIX",  BK4819_REG_13, 3, 0b11,  1},
};

// IU2VTM: all the variables in one structure, see globals.h for the reason.
// The most used bytes are in the first 32.
static struct {
  bool     redrawStatus_;
  bool     redrawScreen_;
  Mode     appMode_;
  State    currentState_;
  State    previousState_;
  bool     isListening_;
  bool     monitorMode_;
  bool     newScanStart_;
  bool     preventKeypress_;
  bool     audioState_;
  bool     isInitialized_;
  bool     isKnownChannel_;
  bool     isNormalizationApplied_;
  bool     isAttenuationApplied_;
  bool     isBlacklistApplied_;
  bool     gTailFound_;
  bool     started_;
  uint8_t  waitingForScanListNumber_;
  uint8_t  menuState_;
  uint8_t  freqInputIndex_;
  uint8_t  freqInputDotIndex_;
  uint8_t  rxChannelDisplayCountdown_;
  uint8_t  scanChannelsCount_;
  uint8_t  blacklistFreqsIdx_;
  KeyboardState kbd_;
  ModulationMode_t         channelModulation_;
  BK4819_FilterBandwidth_t channelBandwidth_;

  SpectrumSettings settings_;
  ScanInfo scanInfo_;
  PeakInfo peak_;
  uint32_t initialFreq_;
  uint32_t currentFreq_;
  uint32_t tempFreq_;
  uint32_t fMeasure_;
  uint32_t lastPeakFrequency_;
  int      channel_;
  uint16_t listenT_;
  uint16_t statuslineUpdateTimer_;

  char     channelName_[12];
  char     rxChannelName_[12];
  KEY_Code_t freqInputArr_[10];
  char     freqInputString_[11];
  uint16_t regs[ARRAY_SIZE(savedRegs)];
  uint16_t rssiHistory_[HISTORY_SIZE];
  uint8_t  gainOffset_[HISTORY_SIZE + 1];
  uint8_t  attenuationOffset_[HISTORY_SIZE + 1];
  uint8_t  scanChannel_[MR_CHANNEL_LAST+3];
  uint16_t blacklistFreqs_[BLACKLIST_SIZE];
} S;

#define redrawStatus               S.redrawStatus_
#define redrawScreen               S.redrawScreen_
#define appMode                    S.appMode_
#define currentState               S.currentState_
#define previousState              S.previousState_
#define isListening                S.isListening_
#define monitorMode                S.monitorMode_
#define newScanStart               S.newScanStart_
#define preventKeypress            S.preventKeypress_
#define audioState                 S.audioState_
#define isInitialized              S.isInitialized_
#define isKnownChannel             S.isKnownChannel_
#define isNormalizationApplied     S.isNormalizationApplied_
#define isAttenuationApplied       S.isAttenuationApplied_
#define isBlacklistApplied         S.isBlacklistApplied_
#define gTailFound                 S.gTailFound_
#define waitingForScanListNumber   S.waitingForScanListNumber_
#define menuState                  S.menuState_
#define freqInputIndex             S.freqInputIndex_
#define freqInputDotIndex          S.freqInputDotIndex_
#define rxChannelDisplayCountdown  S.rxChannelDisplayCountdown_
#define scanChannelsCount          S.scanChannelsCount_
#define blacklistFreqsIdx          S.blacklistFreqsIdx_
#define kbd                        S.kbd_
#define channelModulation          S.channelModulation_
#define channelBandwidth           S.channelBandwidth_
#define settings                   S.settings_
#define scanInfo                   S.scanInfo_
#define peak                       S.peak_
#define initialFreq                S.initialFreq_
#define currentFreq                S.currentFreq_
#define tempFreq                   S.tempFreq_
#define fMeasure                   S.fMeasure_
#define lastPeakFrequency          S.lastPeakFrequency_
#define channel                    S.channel_
#define listenT                    S.listenT_
#define statuslineUpdateTimer      S.statuslineUpdateTimer_
#define channelName                S.channelName_
#define rxChannelName              S.rxChannelName_
#define freqInputArr               S.freqInputArr_
#define freqInputString            S.freqInputString_
#define rssiHistory                S.rssiHistory_
#define gainOffset                 S.gainOffset_
#define attenuationOffset          S.attenuationOffset_
#define scanChannel                S.scanChannel_
#define blacklistFreqs             S.blacklistFreqs_

#ifdef ENABLE_SCAN_RANGES
static bool IsBlacklisted(uint16_t idx);
static uint8_t CurrentScanIndex();
#endif

static void RelaunchScan();
static void CheckIfTailFound();
static void ResetInterrupts();

static uint16_t GetRegMenuValue(uint8_t st) {
  const RegisterSpec *s = &registerSpecs[st];
  return (BK4819_ReadRegister(s->num) >> s->offset) & s->mask;
}

// small text in the frame buffer
static void PrintAt(uint8_t x, uint8_t y, const char *fmt, ...) {
  char    str[24];
  va_list va;
  va_start(va, fmt);
  vsnprintf(str, sizeof(str), fmt, va);
  va_end(va);
  GUI_DisplaySmallest(str, x, y, false, true);
}

static void SetRegMenuValue(uint8_t st, bool add) {
  uint16_t v = GetRegMenuValue(st);
  const RegisterSpec *s = &registerSpecs[st];

  if (add && v <= s->mask - s->inc) {
    v += s->inc;
  } else if (!add && v >= s->inc) {
    v -= s->inc;
  }
  BK4819_SetRegValue(*s, v);
  redrawScreen = true;
}

// Utility functions

KEY_Code_t GetKey() {
  KEY_Code_t btn = KEYBOARD_Poll();
  if (btn == KEY_INVALID && !GPIO_CheckBit(&GPIOC->DATA, GPIOC_PIN_PTT)) {
    btn = KEY_PTT;
  }
  return btn;
}

static int clamp(int v, int min, int max) {
  return v <= min ? min : (v >= max ? max : v);
}

static uint8_t my_abs(signed v) { return v > 0 ? v : -v; }

void SetState(State state) {
  previousState = currentState;
  currentState = state;
  redrawScreen = true;
  redrawStatus = true;
}

// Radio functions

static void ToggleAFBit(bool on) {
  uint16_t reg = BK4819_ReadRegister(BK4819_REG_47);
  reg &= ~(1 << 8);
  if (on)
    reg |= on << 8;
  BK4819_WriteRegister(BK4819_REG_47, reg);
}

static void BackupRegisters() {
  for (unsigned int i = 0; i < ARRAY_SIZE(savedRegs); i++)
    S.regs[i] = BK4819_ReadRegister(savedRegs[i]);
}

static void RestoreRegisters() {
  for (unsigned int i = 0; i < ARRAY_SIZE(savedRegs); i++)
    BK4819_WriteRegister(savedRegs[i], S.regs[i]);
}

static void ToggleAFDAC(bool on) {
  uint32_t Reg = BK4819_ReadRegister(BK4819_REG_30);
  Reg &= ~(1 << 9);
  if (on)
    Reg |= (1 << 9);
  BK4819_WriteRegister(BK4819_REG_30, Reg);
}

static void SetF(uint32_t f) {
  fMeasure = f;
  BK4819_SetFrequency(fMeasure + gEeprom.RX_OFFSET);
  BK4819_PickRXFilterPathBasedOnFrequency(fMeasure);
  uint16_t reg = BK4819_ReadRegister(BK4819_REG_30);
  BK4819_WriteRegister(BK4819_REG_30, 0);
  BK4819_WriteRegister(BK4819_REG_30, reg);
}

// Spectrum related

bool IsPeakOverLevel() { return peak.rssi >= settings.rssiTriggerLevel; }

void CheckIfTailFound()
{
  uint16_t interrupt_status_bits;
  // if interrupt waiting to be handled
  if(BK4819_ReadRegister(BK4819_REG_0C) & 1u) {
    // reset the interrupt
    BK4819_WriteRegister(BK4819_REG_02, 0);
    // fetch the interrupt status bits
    interrupt_status_bits = BK4819_ReadRegister(BK4819_REG_02);
    // if tail found interrupt
    if (interrupt_status_bits & BK4819_REG_02_CxCSS_TAIL)
    {
        gTailFound = true;
        listenT = 0;
        ResetInterrupts();
    }
  }
}

static void ResetInterrupts()
{
  // disable interupts
  BK4819_WriteRegister(BK4819_REG_3F, 0);
  // reset the interrupt
  BK4819_WriteRegister(BK4819_REG_02, 0);
}

static void ResetPeak() {
  peak.t = 0;
  peak.rssi = 0;
}

bool IsCenterMode() { return settings.scanStepIndex < S_STEP_2_5kHz; }
// scan step in 0.01khz
uint16_t GetScanStep() { return scanStepValues[settings.scanStepIndex]; }

uint16_t GetStepsCount() 
{ 
#ifdef ENABLE_SPECTRUM_CHANNEL_SCAN
  if (appMode==CHANNEL_MODE)
  {
    return scanChannelsCount;
  }
#endif
#ifdef ENABLE_SCAN_RANGES
  if(appMode==SCAN_RANGE_MODE) {
    return (gScanRangeStop - gScanRangeStart) / GetScanStep();
  }
#endif
  return 128 >> settings.stepsCount;
}

uint32_t GetBW() { return GetStepsCount() * GetScanStep(); }
uint32_t GetFStart() {
  return IsCenterMode() ? currentFreq - (GetBW() >> 1) : currentFreq;
}

uint32_t GetFEnd() { return currentFreq + GetBW(); }

static void TuneToPeak() {
  scanInfo.f = peak.f;
  scanInfo.rssi = peak.rssi;
  scanInfo.i = peak.i;
  SetF(scanInfo.f);
}
#ifdef ENABLE_SPECTRUM_COPY_VFO
static void ExitAndCopyToVfo() {
  RestoreRegisters();
  if (appMode==CHANNEL_MODE)
  // channel mode
  {
    gEeprom.MrChannel[gEeprom.TX_VFO]     = scanChannel[peak.i-1];
    gEeprom.ScreenChannel[gEeprom.TX_VFO] = scanChannel[peak.i-1];

    gRequestSaveVFO   = true;
    gVfoConfigureMode = VFO_CONFIGURE_RELOAD;
  }
  else
  // frequency mode
  {
    gTxVfo->STEP_SETTING = FREQUENCY_GetStepIdxFromStepFrequency(GetScanStep());
    gTxVfo->Modulation = settings.modulationType;
    gTxVfo->CHANNEL_BANDWIDTH = settings.listenBw;

    SETTINGS_SetVfoFrequency(peak.f);
  
    gRequestSaveChannel = 1;
  }
 
  // Additional delay to debounce keys
  SYSTEM_DelayMs(200);

  isInitialized = false;
}

uint8_t GetScanStepFromStepFrequency(uint16_t stepFrequency) 
{
	for(uint8_t i = 0; i < ARRAY_SIZE(scanStepValues); i++)
		if(scanStepValues[i] == stepFrequency)
			return i;
	return S_STEP_25_0kHz;
}
#endif

// Spectrum settings kept in the free EEPROM block 0x1D00 (8 bytes, byte 7 = 0xA5 when valid)
#define SPECTRUM_SETTINGS_ADDR 0x1D00
static bool LoadSettings(void) {
  uint8_t d[8];
  EEPROM_ReadBuffer(SPECTRUM_SETTINGS_ADDR, d, 8);
  if (d[7] != 0xA5 || (d[0] >> 4) > S_STEP_100_0kHz)
    return false;
  settings.scanStepIndex = d[0] >> 4;
  settings.stepsCount = (d[0] >> 2) & 3;
  settings.listenBw = d[0] & 3;
  settings.dbMax = (int)d[1] * 5 - 130;
  return true;
}

static void SaveSettings(void) {
  uint8_t d[8], o[8];
  EEPROM_ReadBuffer(SPECTRUM_SETTINGS_ADDR, o, 8);
  d[0] = (settings.scanStepIndex << 4) | (settings.stepsCount << 2) | (settings.listenBw & 3);
  d[1] = (settings.dbMax + 130) / 5;
  d[2] = d[3] = d[4] = d[5] = d[6] = 0;
  d[7] = 0xA5;
  for (uint8_t i = 0; i < 8; i++)
    if (d[i] != o[i]) {
      EEPROM_WriteBuffer(SPECTRUM_SETTINGS_ADDR, d, false);
      break;
    }
}

static void DeInitSpectrum() {
  SaveSettings();
  SetF(initialFreq);
  RestoreRegisters();
  gVfoConfigureMode = VFO_CONFIGURE;
  isInitialized = false;
}

uint8_t GetBWRegValueForScan() {
  return scanStepBWRegValues[settings.scanStepIndex];
}
  
uint16_t GetRssi() {
  uint16_t rssi;
    // SYSTICK_DelayUs(800);
  // testing autodelay based on Glitch value

  // testing resolution to sticky squelch issue
  while ((BK4819_ReadRegister(0x63) & 0b11111111) >= 255) {
    SYSTICK_DelayUs(100);
  }
  rssi = BK4819_GetRSSI();
 
  #ifdef ENABLE_SPECTRUM_CHANNEL_SCAN
    if ((appMode==CHANNEL_MODE) && (FREQUENCY_GetBand(fMeasure) > BAND4_174MHz))
    {
      // Increase perceived RSSI for UHF bands to imitate radio squelch
      rssi+=UHF_NOISE_FLOOR;
    }

    rssi+=gainOffset[CurrentScanIndex()];
    rssi-=attenuationOffset[CurrentScanIndex()];

  #endif
  return rssi;
}

static void ToggleAudio(bool on) {
  if (on == audioState) {
    return;
  }
  audioState = on;
  if (on) {
    AUDIO_AudioPathOn();
  } else {
    AUDIO_AudioPathOff();
  }
}

static void ToggleRX(bool on) {
  isListening = on;

  BACKLIGHT_TurnOn();

#ifdef ENABLE_SPECTRUM_SHOW_CHANNEL_NAME
  // automatically switch modulation & bw if known channel
  if (on && isKnownChannel) {
    settings.modulationType = channelModulation;
    settings.listenBw = channelBandwidth;
    memmove(rxChannelName, channelName, sizeof(rxChannelName));
    RADIO_SetModulation(settings.modulationType);
    BK4819_InitAGC(gEeprom.RX_AGC, settings.modulationType);
    redrawScreen = true;
  }
#endif

  // turn on green led only if screen brightness is over 7
  if(gEeprom.BACKLIGHT_MAX > 7)
    BK4819_ToggleGpioOut(BK4819_GPIO6_PIN2_GREEN, on);

  ToggleAudio(on);
  ToggleAFDAC(on);
  ToggleAFBit(on);

  if (on)
  {
    listenT = SQUELCH_OFF_DELAY;
    BK4819_SetFilterBandwidth(settings.listenBw, false);

    gTailFound=false;

    // turn on CSS tail found interrupt
    BK4819_WriteRegister(BK4819_REG_3F, BK4819_REG_02_CxCSS_TAIL);

    // keep backlight and bold channel name display on as long as we are receiving
    gBacklightCountdown = 0;
    rxChannelDisplayCountdown = 0;
  } else
  {
    if(appMode!=CHANNEL_MODE)
      BK4819_WriteRegister(0x43, GetBWRegValueForScan());

    // keep displaying the received channel for a second or so
    rxChannelDisplayCountdown = 4;
  }
}

// Scan info

static void ResetScanStats() {
  scanInfo.rssi = 0;
  scanInfo.rssiMax = 0;
  scanInfo.iPeak = 0;
  scanInfo.fPeak = 0;
}

static void InitScan() {
  ResetScanStats();
  scanInfo.i = 0;
  scanInfo.f = GetFStart();

  scanInfo.scanStep = GetScanStep();
  scanInfo.measurementsCount = GetStepsCount();
  // prevents phantom channel bar
  if(appMode==CHANNEL_MODE)
    scanInfo.measurementsCount++;
}

// resets modifiers like blacklist, attenuation, normalization
static void ResetModifiers() {
  for (int i = 0; i < 128; ++i) {
    if (rssiHistory[i] == RSSI_MAX_VALUE)
      rssiHistory[i] = 0;
  }
#ifdef ENABLE_SCAN_RANGES
  memset(blacklistFreqs, 0, sizeof(blacklistFreqs));
  blacklistFreqsIdx = 0;
#endif
  if(appMode==CHANNEL_MODE){
      LoadValidMemoryChannels(255);
      AutoAdjustResolution();
  }
  ToggleNormalizeRssi(false);
  memset(attenuationOffset, 0, sizeof(attenuationOffset));
  isAttenuationApplied = false;
  isBlacklistApplied = false;
  RelaunchScan();
}

static void RelaunchScan() {
  InitScan();
  ResetPeak();
  ToggleRX(false);
#ifdef SPECTRUM_AUTOMATIC_SQUELCH
  settings.rssiTriggerLevel = RSSI_MAX_VALUE;
#endif
  preventKeypress = true;
  scanInfo.rssiMin = RSSI_MAX_VALUE;
}

static void UpdateScanInfo() {
  if (scanInfo.rssi > scanInfo.rssiMax) {
    scanInfo.rssiMax = scanInfo.rssi;
    scanInfo.fPeak = scanInfo.f;
    scanInfo.iPeak = scanInfo.i;
  }
  // add attenuation offset to prevent noise floor lowering when attenuated rx is over
  // essentially we measure non-attenuated lowest rssi
  if (scanInfo.rssi+attenuationOffset[CurrentScanIndex()] < scanInfo.rssiMin) {
    scanInfo.rssiMin = scanInfo.rssi;
    settings.dbMin = Rssi2DBm(scanInfo.rssiMin);
    redrawStatus = true;
  }
}

static void AutoTriggerLevel() {
  if (settings.rssiTriggerLevel == RSSI_MAX_VALUE) {
    settings.rssiTriggerLevel = clamp(scanInfo.rssiMax + 8, 0, RSSI_MAX_VALUE);
  }
}

static void UpdatePeakInfoForce() {
  peak.t = 0;
  peak.rssi = scanInfo.rssiMax;
  peak.f = scanInfo.fPeak;
  peak.i = scanInfo.iPeak;
  #ifdef ENABLE_SPECTRUM_SHOW_CHANNEL_NAME
    LookupChannelInfo();
  #endif
  AutoTriggerLevel();
}

static void UpdatePeakInfo() {
  if (peak.f == 0 || peak.t >= 1024 || peak.rssi < scanInfo.rssiMax)
    UpdatePeakInfoForce();
}

static void Measure() 
{ 
  uint16_t rssi = scanInfo.rssi = GetRssi();
  #ifdef ENABLE_SCAN_RANGES  
    if(scanInfo.measurementsCount > 128) {
      uint8_t idx = CurrentScanIndex();
      if(rssiHistory[idx] < rssi || isListening) 
        rssiHistory[idx] = rssi;
      rssiHistory[(idx+1)%128] = 0;
      return;
    }
  #endif
  rssiHistory[scanInfo.i] = rssi;
}

// Update things by keypress

static uint16_t dbm2rssi(int dBm)
{
  return (dBm + 160)*2;
}

static void ClampRssiTriggerLevel()
{
  settings.rssiTriggerLevel = clamp(settings.rssiTriggerLevel, dbm2rssi(settings.dbMin), dbm2rssi(settings.dbMax));
}

static void UpdateRssiTriggerLevel(bool inc) {
  if (inc)
      settings.rssiTriggerLevel += 2;
  else
      settings.rssiTriggerLevel -= 2;

  ClampRssiTriggerLevel();

  redrawScreen = true;
  redrawStatus = true;
}

static void UpdateDBMax(bool inc) {
  if (inc && settings.dbMax < 10) {
    settings.dbMax += 1;
  } else if (!inc && settings.dbMax > settings.dbMin) {
    settings.dbMax -= 1;
  } else {
    return;
  }

  ClampRssiTriggerLevel();
  redrawStatus = true;
  redrawScreen = true;
  SYSTEM_DelayMs(20);
}

static void UpdateScanStep(bool inc) {
  if (inc && settings.scanStepIndex < S_STEP_100_0kHz) {
    settings.scanStepIndex++;
  } else if (!inc && settings.scanStepIndex > 0) {
    settings.scanStepIndex--;
  } else {
    return;
  }
  settings.frequencyChangeStep = GetBW() >> 1;
  ResetModifiers();
  redrawScreen = true;
}

static void UpdateCurrentFreq(bool inc) {
  if (inc && currentFreq < F_MAX) {
    currentFreq += settings.frequencyChangeStep;
  } else if (!inc && currentFreq > RX_freq_min() && currentFreq > settings.frequencyChangeStep) {
    currentFreq -= settings.frequencyChangeStep;
  } else {
    return;
  }
  ResetModifiers();
  redrawScreen = true;
}

static void UpdateCurrentFreqStill(bool inc) {
  uint8_t offset = modulationTypeTuneSteps[settings.modulationType];
  uint32_t f = fMeasure;
  if (inc && f < F_MAX) {
    f += offset;
  } else if (!inc && f > RX_freq_min()) {
    f -= offset;
  }
  SetF(f);
  redrawScreen = true;
}

static void AutoAdjustFreqChangeStep() {
  settings.frequencyChangeStep = GetBW() >> 1;
}

static void ToggleModulation() {
  if (settings.modulationType < MODULATION_UKNOWN - 1) {
    settings.modulationType++;
  } else {
    settings.modulationType = MODULATION_FM;
  }
  RADIO_SetModulation(settings.modulationType);
  BK4819_InitAGC(gEeprom.RX_AGC, settings.modulationType);
  redrawScreen = true;
}

static void ToggleListeningBW() {
  settings.listenBw = ACTION_NextBandwidth(settings.listenBw, false);
  redrawScreen = true;
}

static void ToggleBacklight() {
  settings.backlightAlwaysOn = !settings.backlightAlwaysOn;
  if (settings.backlightAlwaysOn) {
    BACKLIGHT_TurnOn();
  } else {
    if (!isListening)
      BACKLIGHT_TurnOff();
  }
}

static void ToggleStepsCount() {
  if (settings.stepsCount == STEPS_128) {
    settings.stepsCount = STEPS_16;
  } else {
    settings.stepsCount--;
  }
  AutoAdjustFreqChangeStep();
  ResetModifiers();
  redrawScreen = true;
}

static void ResetFreqInput() {
  tempFreq = 0;
  for (int i = 0; i < 10; ++i) {
    freqInputString[i] = '-';
  }
}

static void FreqInput() {
  freqInputIndex = 0;
  freqInputDotIndex = 0;
  ResetFreqInput();
  SetState(FREQ_INPUT);
}

static void UpdateFreqInput(KEY_Code_t key) {
  if (key != KEY_EXIT && freqInputIndex >= 10) {
    return;
  }
  if (key == KEY_STAR) {
    if (freqInputIndex == 0 || freqInputDotIndex) {
      return;
    }
    freqInputDotIndex = freqInputIndex;
  }
  if (key == KEY_EXIT) {
    freqInputIndex--;
    if(freqInputDotIndex==freqInputIndex)
      freqInputDotIndex = 0;    
  } else {
    freqInputArr[freqInputIndex++] = key;
  }

  ResetFreqInput();

  uint8_t dotIndex =
      freqInputDotIndex == 0 ? freqInputIndex : freqInputDotIndex;

  KEY_Code_t digitKey;
  for (int i = 0; i < 10; ++i) {
    if (i < freqInputIndex) {
      digitKey = freqInputArr[i];
      freqInputString[i] = digitKey <= KEY_9 ? '0' + digitKey-KEY_0 : '.';
    } else {
      freqInputString[i] = '-';
    }
  }

  uint32_t base = 100000; // 1MHz in BK units
  for (int i = dotIndex - 1; i >= 0; --i) {
    tempFreq += (freqInputArr[i]-KEY_0) * base;
    base *= 10;
  }

  base = 10000; // 0.1MHz in BK units
  if (dotIndex < freqInputIndex) {
    for (int i = dotIndex + 1; i < freqInputIndex; ++i) {
      tempFreq += (freqInputArr[i]-KEY_0) * base;
      base /= 10;
    }
  }
  redrawScreen = true;
}

static void Blacklist() {
#ifdef ENABLE_SCAN_RANGES
  blacklistFreqs[blacklistFreqsIdx++ % ARRAY_SIZE(blacklistFreqs)] = peak.i;
  rssiHistory[CurrentScanIndex()] = RSSI_MAX_VALUE;
#endif
  if (peak.i < HISTORY_SIZE)  // more steps than this in the scan range mode
    rssiHistory[peak.i] = RSSI_MAX_VALUE;
  isBlacklistApplied = true;
  ResetPeak();
  ToggleRX(false);
  ResetScanStats();
}

#ifdef ENABLE_SCAN_RANGES
static uint8_t CurrentScanIndex()
{
  if(scanInfo.measurementsCount > 128) {
    uint8_t i = (uint32_t)ARRAY_SIZE(rssiHistory) * 1000 / scanInfo.measurementsCount * scanInfo.i / 1000;
    return i;
  }
  else
  {
    return scanInfo.i;
  }
  
}

static bool IsBlacklisted(uint16_t idx)
{
  for(uint8_t i = 0; i < ARRAY_SIZE(blacklistFreqs); i++)
    if(blacklistFreqs[i] == idx)
      return true;
  return false;
}
#endif

// Draw things

// applied x2 to prevent initial rounding
uint8_t Rssi2PX(uint16_t rssi, uint8_t pxMin, uint8_t pxMax) {
  const int DB_MIN = settings.dbMin << 1;
  const int DB_MAX = settings.dbMax << 1;
  const int DB_RANGE = DB_MAX - DB_MIN;

  const uint8_t PX_RANGE = pxMax - pxMin;

  int dbm = clamp(rssi - (160 << 1), DB_MIN, DB_MAX);

  return ((dbm - DB_MIN) * PX_RANGE + DB_RANGE / 2) / DB_RANGE + pxMin;
}

uint8_t Rssi2Y(uint16_t rssi) {
  return DrawingEndY - Rssi2PX(rssi, 0, DrawingEndY);
}

static void DrawSpectrum() {
  for (uint8_t x = 0; x < 128; ++x) {
    uint16_t rssi = rssiHistory[x >> settings.stepsCount];
    if (rssi != RSSI_MAX_VALUE) {
      DrawVLine(Rssi2Y(rssi), DrawingEndY, x, true);
    }
  }
}

static void DrawStatus() {
  char str[20];

  sprintf(str, "%d/%d", settings.dbMin, settings.dbMax);
  GUI_DisplaySmallest(str, 0, 1, true, true);

  // display scanlists
  if(appMode==CHANNEL_MODE) {
    // waitingForScanListNumber: 0 = no, 1 = toggle a list, 2 = only one list
    bool show = waitingForScanListNumber != 0;

    strcpy(str, "SL ");
    for (unsigned int i = 1; i <= 15; i++) {
      str[i+2] = " _="[waitingForScanListNumber];
      if (settings.scanListEnabled[i-1]) {
        show = true;
        str[i+2] = '0' + i % 10;
      }
    }
    str[18] = '\0';
    if (show)
      GUI_DisplaySmallest(str, 42, 1, true, true);
  }

  BOARD_ADC_GetBatteryInfo(&gBatteryVoltages[gBatteryCheckCounter++ % 4]);

  uint16_t voltage = (gBatteryVoltages[0] + gBatteryVoltages[1] + gBatteryVoltages[2] +
             gBatteryVoltages[3]) /
            4 * 760 / gBatteryCalibration[3];

  unsigned perc = BATTERY_VoltsToPercent(voltage);

  // sprintf(String, "%d %d", voltage, perc);
  // GUI_DisplaySmallest(String, 48, 1, true, true);

  gStatusLine[116] = 0b00011100;
  gStatusLine[117] = 0b00111110;
  for (int i = 118; i <= 126; i++) {
    gStatusLine[i] = 0b00100010;
  }
  
  for (unsigned i = 127; i >= 118; i--) {
    if (127 - i <= (perc+5)*9/100) {
      gStatusLine[i] = 0b00111110;
    }
  }
}

static void DrawF(uint32_t f) {
  char str[16];

  sprintf(str, "%u.%05u", f / 100000, f % 100000);
  UI_PrintStringSmall(str, 1, 127, 1);

#ifdef ENABLE_SPECTRUM_SHOW_CHANNEL_NAME
  if (rxChannelName[0] != '\0')
    UI_PrintStringSmallBold(rxChannelName, 1, 127, 0);
  else if (isKnownChannel)
    UI_PrintStringSmall(channelName, 1, 127, 0);
#endif
  PrintAt(116, 1, "%3s", STR_Pick(gModulationStr, settings.modulationType));
  PrintAt(108, 7, "%s", STR_Pick(bwNames, settings.listenBw));
}
#ifdef ENABLE_SPECTRUM_SHOW_CHANNEL_NAME
  void LookupChannelInfo() {
    if (lastPeakFrequency == peak.f) 
      return;
    
    lastPeakFrequency = peak.f;
    
    channel = BOARD_gMR_fetchChannel(peak.f);

    isKnownChannel = channel == -1 ? false : true;

    if (isKnownChannel){
      memmove(channelName, gMR_ChannelFrequencyAttributes[channel].Name, sizeof(channelName));
      LookupChannelModulation();
    }

    redrawStatus = true;
  }

void LookupChannelModulation() {
	  uint16_t base;
		base = channel * 16;

		uint8_t tmp;
		uint8_t data[8];

		EEPROM_ReadBuffer(base + 8, data, sizeof(data));

		tmp = data[3] >> 4;
		if (tmp >= MODULATION_UKNOWN)
			tmp = MODULATION_FM;
		channelModulation = tmp;

		if (data[4] == 0xFF)
		{
			channelBandwidth = BK4819_FILTER_BW_WIDE;
		}
		else
		{
			const uint8_t d4 = data[4];
			channelBandwidth = !!((d4 >> 1) & 1u);
			if(channelBandwidth != BK4819_FILTER_BW_WIDE)
				channelBandwidth = ((d4 >> 5) & 3u) + 1;
		}	

}
#endif

static void DrawNums() {

  if (currentState == SPECTRUM) {
    PrintAt(0, 1, isNormalizationApplied ? "N(%ux)" : "%ux", GetStepsCount());

    if (appMode==CHANNEL_MODE)
      PrintAt(0, 7, "M%i", channel+1);
    else
      PrintAt(0, 7, "%u.%02uk", GetScanStep() / 100, GetScanStep() % 100);
  }

  if (appMode==CHANNEL_MODE)
  {
    PrintAt(0, 49, "M:%d", scanChannel[0]+1);
    // no channels in the enabled lists: don't read before the array
    PrintAt(108, 49, "M:%d", scanChannel[scanChannelsCount ? scanChannelsCount-1 : 0]+1);
  }
  else
  {
    PrintAt(0, 49, "%u.%05u", GetFStart() / 100000, GetFStart() % 100000);
    PrintAt(93, 49, "%u.%05u", GetFEnd() / 100000, GetFEnd() % 100000);
  }

  if(isAttenuationApplied)
    PrintAt(52, 49, "ATT");

  if(isBlacklistApplied)
    PrintAt(67, 49, "BL");
}

static void DrawRssiTriggerLevel() {
  if (settings.rssiTriggerLevel == RSSI_MAX_VALUE || monitorMode)
    return;
  uint8_t y = Rssi2Y(settings.rssiTriggerLevel);
  for (uint8_t x = 0; x < 128; x += 2) {
    PutPixel(x, y, true);
  }
}

static void DrawTicks() {
  uint32_t f = GetFStart();
  uint32_t span = GetFEnd() - GetFStart();
  uint32_t step = span / 128;
  for (uint8_t i = 0; i < 128; i += (1 << settings.stepsCount)) {
    f = GetFStart() + span * i / 128;
    uint8_t barValue = 0b00000001;
    (f % 10000) < step && (barValue |= 0b00000010);
    (f % 50000) < step && (barValue |= 0b00000100);
    (f % 100000) < step && (barValue |= 0b00011000);

    gFrameBuffer[5][i] |= barValue;
  }
  memset(gFrameBuffer[5] + 1, 0x80, 3);
  memset(gFrameBuffer[5] + 124, 0x80, 3);

  gFrameBuffer[5][0] = 0xff;
  gFrameBuffer[5][127] = 0xff;
}

static void DrawArrow(uint8_t x) {
  for (signed i = -2; i <= 2; ++i) {
    signed v = x + i;
    if (!(v & 128)) {
      gFrameBuffer[5][v] |= (0b01111000 << my_abs(i)) & 0b01111000;
    }
  }
}

static void OnKeyDown(uint8_t key) {
  if (!isListening)
    BACKLIGHT_TurnOn();

  if (waitingForScanListNumber > 0) {
    int scanListNumber = 0;

    if (key == KEY_0)
      scanListNumber = 10;
    else if (key <= KEY_9)
      scanListNumber = key;
    else if (key == KEY_STAR)
      scanListNumber = 11;
    else if (key == KEY_F)
      scanListNumber = 12;
    else if (key >= KEY_MENU && key <= KEY_DOWN)
      scanListNumber = key + 3;
    
    if (scanListNumber > 0)
      ToggleScanList(scanListNumber, waitingForScanListNumber - 1);

    waitingForScanListNumber = 0;
    redrawStatus = true;

    return;
  }

  switch (key) {
  case KEY_3:
    UpdateDBMax(true);
    break;
  case KEY_9:
    UpdateDBMax(false);
    break;
  case KEY_1:
    if(appMode!=CHANNEL_MODE)
    {
      UpdateScanStep(true);
    }
    break;
  case KEY_7:
    if(appMode!=CHANNEL_MODE)
    {
      UpdateScanStep(false);
    }
    break;
  case KEY_2:
    ToggleNormalizeRssi(!isNormalizationApplied);
    break;
  case KEY_8:
    ToggleBacklight();
    break;
  case KEY_UP:
#ifdef ENABLE_SCAN_RANGES
    if(appMode==FREQUENCY_MODE)
    {
#endif
      UpdateCurrentFreq(true);
    }
    else
    {
      ResetModifiers();
    }
    break;
  case KEY_DOWN:
#ifdef ENABLE_SCAN_RANGES
    if(appMode==FREQUENCY_MODE)
    {
#endif
      UpdateCurrentFreq(false);
    }
    else
    {
      ResetModifiers();
    }
    break;
  case KEY_SIDE1:
    Blacklist();
    break;
  case KEY_STAR:
    UpdateRssiTriggerLevel(true);
    break;
  case KEY_F:
    UpdateRssiTriggerLevel(false);
    break;
  case KEY_5:
#ifdef ENABLE_SCAN_RANGES
    if(appMode==FREQUENCY_MODE)
#endif  
      FreqInput();
    if (appMode==CHANNEL_MODE) {
      waitingForScanListNumber = 2;
      redrawStatus = true;
    }
    break;
  case KEY_0:
    ToggleModulation();
    break;
  case KEY_6:
    ToggleListeningBW();
    break;
  case KEY_4:
    if(appMode==CHANNEL_MODE)
    {
      // ToggleScanList();
      waitingForScanListNumber = 1;
      redrawStatus = true;
    }
    else if (appMode!=SCAN_RANGE_MODE)
    {
      ToggleStepsCount();
    }
    break;
  case KEY_SIDE2:
    Attenuate(ATTENUATE_STEP);
    break;
  case KEY_PTT:
    #ifdef ENABLE_SPECTRUM_COPY_VFO
      ExitAndCopyToVfo();
    #else
    SetState(STILL);
    TuneToPeak();
    #endif
    break;
  case KEY_MENU:
    #ifdef ENABLE_SPECTRUM_COPY_VFO
      SetState(STILL);
      TuneToPeak();
    #endif
    break;
  case KEY_EXIT:
    if (menuState) {
      menuState = 0;
      break;
    }
    DeInitSpectrum();
    break;
  default:
    break;
  }
}

static void OnKeyDownFreqInput(uint8_t key) {
  switch (key) {
  case KEY_0:
  case KEY_1:
  case KEY_2:
  case KEY_3:
  case KEY_4:
  case KEY_5:
  case KEY_6:
  case KEY_7:
  case KEY_8:
  case KEY_9:
  case KEY_STAR:
    UpdateFreqInput(key);
    break;
  case KEY_EXIT:
    if (freqInputIndex == 0) {
      SetState(previousState);
      break;
    }
    UpdateFreqInput(key);
    break;
  case KEY_MENU:
    if (tempFreq < RX_freq_min() || tempFreq > F_MAX) {
      break;
    }
    SetState(previousState);
    currentFreq = tempFreq;
    if (currentState == SPECTRUM) {
      ResetModifiers();
    } else {
      SetF(currentFreq);
    }
    break;
  default:
    break;
  }
}

void OnKeyDownStill(KEY_Code_t key) {
  switch (key) {
  case KEY_3:
    UpdateDBMax(true);
    break;
  case KEY_9:
    UpdateDBMax(false);
    break;
  case KEY_UP:
    if (menuState) {
      SetRegMenuValue(menuState, true);
      break;
    }
    UpdateCurrentFreqStill(true);
    break;
  case KEY_DOWN:
    if (menuState) {
      SetRegMenuValue(menuState, false);
      break;
    }
    UpdateCurrentFreqStill(false);
    break;
  case KEY_STAR:
    UpdateRssiTriggerLevel(true);
    break;
  case KEY_F:
    UpdateRssiTriggerLevel(false);
    break;
  case KEY_5:
    FreqInput();
    break;
  case KEY_0:
    ToggleModulation();
    break;
  case KEY_6:
    ToggleListeningBW();
    break;
  case KEY_SIDE1:
    monitorMode = !monitorMode;
    break;
  case KEY_SIDE2:
    ToggleBacklight();
    break;
  case KEY_PTT:
    #ifdef ENABLE_SPECTRUM_COPY_VFO
      ExitAndCopyToVfo();
    #endif
    break;
  case KEY_MENU:
    if (menuState == ARRAY_SIZE(registerSpecs) - 1) {
      menuState = 1;
    } else {
      menuState++;
    }
    redrawScreen = true;
    break;
  case KEY_EXIT:
    if (!menuState) {
      SetState(SPECTRUM);
      monitorMode = false;
      RelaunchScan();
      break;
    }
    menuState = 0;
    break;
  default:
    break;
  }
}

static void RenderFreqInput() {
  UI_PrintString(freqInputString, 2, 127, 0, 8);
}

static void RenderStatus() {
  memset(gStatusLine, 0, sizeof(gStatusLine));
  DrawStatus();
  ST7565_BlitStatusLine();
}

static void RenderSpectrum() {
  DrawTicks();
  if((appMode==CHANNEL_MODE)&&(GetStepsCount()<128u))
  {
    DrawArrow(peak.i * (settings.stepsCount + 1));
  }
  else
  {
    DrawArrow(128u * peak.i / GetStepsCount());
  }
  DrawSpectrum();
  DrawRssiTriggerLevel();
  DrawF(peak.f);
  DrawNums();
}

static void RenderStill() {
  DrawF(fMeasure);

  const uint8_t METER_PAD_LEFT = 3;

  for (int i = 0; i < 121; i++) {
    if (i % 10 == 0) {
      gFrameBuffer[2][i + METER_PAD_LEFT] = 0b01110000;
    } else if (i % 5 == 0) {
      gFrameBuffer[2][i + METER_PAD_LEFT] = 0b00110000;
    } else {
      gFrameBuffer[2][i + METER_PAD_LEFT] = 0b00010000;
    }
  }

  uint8_t x = Rssi2PX(scanInfo.rssi, 0, 121);
  for (int i = 0; i < x; ++i) {
    if (i % 5) {
      gFrameBuffer[2][i + METER_PAD_LEFT] |= 0b00000111;
    }
  }

  sLevelAttributes sLevelAtt;
  sLevelAtt = GetSLevelAttributes(scanInfo.rssi, fMeasure);

  PrintAt(4, 25, (sLevelAtt.over > 0) ? "S%2d+%2d" : "S%2d", sLevelAtt.sLevel, sLevelAtt.over);
  PrintAt(40, 25, "%d dBm", sLevelAtt.dBmRssi);

  if (!monitorMode) {
    uint8_t x = Rssi2PX(settings.rssiTriggerLevel, 0, 121);
    gFrameBuffer[2][METER_PAD_LEFT + x] = 0b11111111;
  }

  // gain registers
  for (unsigned int idx = 1; idx <= 4; ++idx) {
    const uint8_t x = 4 + (idx - 1) * 30;
    char str[8];
    if (menuState == idx) {
      memset(gFrameBuffer[4] + x, 0xFF, 30);
      memset(gFrameBuffer[5] + x, 0xFF, 30);
    }
    GUI_DisplaySmallest(registerSpecs[idx].name, x + 2, 4 * 8 + 2, false, menuState != idx);
    sprintf(str, "%u", GetRegMenuValue(idx));
    GUI_DisplaySmallest(str, x + 2, 5 * 8 + 1, false, menuState != idx);
  }
}

static void Render() {
  memset(gFrameBuffer, 0, sizeof(gFrameBuffer));

  switch (currentState) {
  case SPECTRUM:
    RenderSpectrum();
    break;
  case FREQ_INPUT:
    RenderFreqInput();
    break;
  case STILL:
    RenderStill();
    break;
  }

  ST7565_BlitFullScreen();
}

bool HandleUserInput() {
  kbd.prev = kbd.current;
  kbd.current = GetKey();

  if (kbd.current != KEY_INVALID && kbd.current == kbd.prev) {
    if(kbd.counter < 16)
      kbd.counter++;
    else
      kbd.counter-=3;
    SYSTEM_DelayMs(20);
  }
  else {
    kbd.counter = 0;
  }

  if (kbd.counter == 3 || kbd.counter == 16) {
    switch (currentState) {
    case SPECTRUM:
      OnKeyDown(kbd.current);
      break;
    case FREQ_INPUT:
      OnKeyDownFreqInput(kbd.current);
      break;
    case STILL:
      OnKeyDownStill(kbd.current);
      break;
    }
  }

  return true;
}

static void Scan() {
  if (rssiHistory[scanInfo.i] != RSSI_MAX_VALUE
#ifdef ENABLE_SCAN_RANGES
  && !IsBlacklisted(scanInfo.i)
#endif
  ) {
    SetF(scanInfo.f);
    Measure();
    UpdateScanInfo();
  }
}

static void NextScanStep() {
  ++peak.t;
  #ifdef ENABLE_SPECTRUM_CHANNEL_SCAN
    // channel mode
    if (appMode==CHANNEL_MODE)
    {
      int currentChannel = scanChannel[scanInfo.i];
      scanInfo.f =  gMR_ChannelFrequencyAttributes[currentChannel].Frequency;
      ++scanInfo.i; 
    }
    else
    // frequency mode
    {
      ++scanInfo.i; 
      scanInfo.f += scanInfo.scanStep;
    }
    
  #else
    ++scanInfo.i;
    scanInfo.f += scanInfo.scanStep;
  #endif

}

static void UpdateScan() {
  Scan();

  if (scanInfo.i < GetStepsCount()) {
    NextScanStep();
    return;
  }

  if(scanInfo.measurementsCount < 128)
    memset(&rssiHistory[scanInfo.measurementsCount], 0, 
      sizeof(rssiHistory) - scanInfo.measurementsCount*sizeof(rssiHistory[0]));

  redrawScreen = true;
  preventKeypress = false;

  UpdatePeakInfo();
  if (IsPeakOverLevel()) {
    ToggleRX(true);
    TuneToPeak();
    return;
  }

  newScanStart = true;
}

static void UpdateStill() {
  Measure();
  redrawScreen = true;
  preventKeypress = false;

  peak.rssi = scanInfo.rssi;
  AutoTriggerLevel();

  ToggleRX(IsPeakOverLevel() || monitorMode);
}

static void UpdateListening() {
  preventKeypress = false;
  if (currentState == STILL) {
    listenT = 0;
  }
  if (listenT) {
    listenT--;
    SYSTEM_DelayMs(1);
    return;
  }

  if (currentState == SPECTRUM) {
    if(appMode!=CHANNEL_MODE)
      BK4819_WriteRegister(0x43, GetBWRegValueForScan());
    Measure();
    BK4819_SetFilterBandwidth(settings.listenBw, false);
  } else {
    Measure();
  }

  peak.rssi = scanInfo.rssi;
  redrawScreen = true;

  CheckIfTailFound();

  if ((IsPeakOverLevel() || monitorMode) && !gTailFound) {
    listenT = SQUELCH_OFF_DELAY;
    return;
  }

  ToggleRX(false);
  ResetScanStats();
}

static void Tick() {
  if (gNextTimeslice_500ms) {
    if (gBacklightCountdown > 0)
      if (--gBacklightCountdown == 0)
				if (!settings.backlightAlwaysOn)
					BACKLIGHT_TurnOff();   // turn backlight off

    if (rxChannelDisplayCountdown > 0)
      if (--rxChannelDisplayCountdown == 0)
        if (!isListening)
          rxChannelName[0] = '\0';

    gNextTimeslice_500ms = false;

#ifdef ENABLE_SCAN_RANGES
    // if a lot of steps then it takes long time
    // we don't want to wait for whole scan
    // listening has it's own timer
    if(GetStepsCount()>128 && !isListening) {
      UpdatePeakInfo();
      if (IsPeakOverLevel()) {
        ToggleRX(true);
        TuneToPeak();
        return;
      }
      redrawScreen = true;
      preventKeypress = false;
    }
  }
#endif

  if (!preventKeypress) {
    HandleUserInput();
  }
  if (newScanStart) {
    InitScan();
    newScanStart = false;
  }
  if (isListening && currentState != FREQ_INPUT) {
    UpdateListening();
  } else {
    if (currentState == SPECTRUM) {
      UpdateScan();
    } else if (currentState == STILL) {
      UpdateStill();
    }
  }
  if (redrawStatus || ++statuslineUpdateTimer > 4096) {
    RenderStatus();
    redrawStatus = false;
    statuslineUpdateTimer = 0;
  }
  if (redrawScreen) {
    Render();
    redrawScreen = false;
  }
}

#ifdef ENABLE_SPECTRUM_CHANNEL_SCAN
void APP_RunSpectrum(Mode mode) {
  if (!S.started_) {  // first time: the settings not zero
    S.started_ = true;
    settings.scanStepIndex = S_STEP_25_0kHz;
    settings.rssiTriggerLevel = 150;
    settings.dbMin = -130;
    settings.dbMax = -50;
    audioState = true;
    kbd.current = kbd.prev = KEY_INVALID;
  }
  // reset modifiers if we launched in a different then previous mode
  if(appMode!=mode){
    ResetModifiers();
  }
  appMode = mode;
#else
void APP_RunSpectrum() {
#endif
  #ifdef ENABLE_SPECTRUM_CHANNEL_SCAN
    if (appMode==CHANNEL_MODE)
    {
      LoadValidMemoryChannels(255);
      AutoAdjustResolution();
    }
  #endif
  #ifdef ENABLE_SCAN_RANGES
    if(mode==SCAN_RANGE_MODE) {
      currentFreq = initialFreq = gScanRangeStart;
      for(uint8_t i = 0; i < ARRAY_SIZE(scanStepValues); i++) {
        if(scanStepValues[i] >= gTxVfo->StepFrequency) {
          settings.scanStepIndex = i;
          break;
        }
      }
      settings.stepsCount = STEPS_128;
    }
    else
  #endif

  currentFreq = initialFreq = gTxVfo->pRX->Frequency;

  BackupRegisters();

  ResetInterrupts();

  // turn of GREEN LED if spectrum was started during active RX
  BK4819_ToggleGpioOut(BK4819_GPIO6_PIN2_GREEN, false);

  isListening = true; // to turn off RX later
  redrawStatus = true;
  redrawScreen = true;
  newScanStart = true;


  ToggleRX(true), ToggleRX(false); // hack to prevent noise when squelch off
  #ifdef ENABLE_SPECTRUM_COPY_VFO
    RADIO_SetModulation(settings.modulationType = gTxVfo->Modulation);
    BK4819_SetFilterBandwidth(settings.listenBw = gTxVfo->CHANNEL_BANDWIDTH, false);
    settings.scanStepIndex = GetScanStepFromStepFrequency(gTxVfo->StepFrequency);
  #else
    RADIO_SetModulation(settings.modulationType = MODULATION_FM);
    BK4819_SetFilterBandwidth(settings.listenBw = BK4819_FILTER_BW_WIDE, false);
  #endif

  if (mode != SCAN_RANGE_MODE) LoadSettings();
  AutoAdjustFreqChangeStep();

  RelaunchScan();

  for (int i = 0; i < 128; ++i) {
    rssiHistory[i] = 0;
  }

  isInitialized = true;

  while (isInitialized) {
    Tick();
  }
}

#ifdef ENABLE_SPECTRUM_CHANNEL_SCAN
  void LoadValidMemoryChannels(int latestScanListNumber)
  {
    memset(scanChannel,0,sizeof(scanChannel));
    scanChannelsCount = 0;
    bool listsEnabled = false;
    
    // loop through all scanlists
    for (int sl=1; sl <= 16; sl++) {
      // skip disabled scanlist
      if (sl <= 15 && !settings.scanListEnabled[sl-1])
        continue;

      // valid scanlist is enabled
      if (sl <= 15 && settings.scanListEnabled[sl-1])
        listsEnabled = true;
      
      // break if some lists were enabled, else scan all channels
      if (sl > 15 && listsEnabled)
        break;

      uint8_t offset = scanChannelsCount;
      uint8_t listChannelsCount = RADIO_ValidMemoryChannelsCount(listsEnabled, sl-1);
      scanChannelsCount += listChannelsCount;
      signed int channelIndex=-1;
      for(int i=0; i < listChannelsCount; i++)
      {
        int nextChannel;
        nextChannel = RADIO_FindNextChannel((channelIndex)+1, 1, listsEnabled, sl-1);

        if (nextChannel == 0xFF)
        {	// no valid channel found
          break;
        }
        else
        {
          channelIndex = nextChannel;
          scanChannel[offset+i]=channelIndex;
          if (sl == latestScanListNumber && i == 0) {
            // put the name of the first channel from the just-enabled list in rxChannelName
            // so it will show briefly on the screen
            memmove(rxChannelName, gMR_ChannelFrequencyAttributes[channelIndex].Name, sizeof(rxChannelName));
            rxChannelDisplayCountdown = 4;
            redrawScreen = true;
          }
        }
      }
    }
  }

  void ToggleScanList(int scanListNumber, int single)
  {
    // if (settings.scanList==S_SCAN_LIST_ALL)
    // {
    //   settings.scanList=S_SCAN_LIST_1;
    // }
    // else
    // {
    //   settings.scanList++;
    // }

    if (single)
      memset(settings.scanListEnabled, 0, sizeof(settings.scanListEnabled));
  
    settings.scanListEnabled[scanListNumber-1] = !settings.scanListEnabled[scanListNumber-1];

    // if scanlist was toggled on, save its number in latest
    int latest = 255;
    if (settings.scanListEnabled[scanListNumber-1])
      latest = scanListNumber;
    LoadValidMemoryChannels(latest);
    ResetModifiers();
    AutoAdjustResolution();
  }

  void AutoAdjustResolution()
  {
    if (GetStepsCount() <= 64)
    {
      settings.stepsCount = STEPS_64;
    }
    else
    {
      settings.stepsCount = STEPS_128;
    }
  }
  // 2024 by kamilsss655  -> https://github.com/kamilsss655
  // flattens spectrum by bringing all the rssi readings to the peak value
  void ToggleNormalizeRssi(bool on)
  {
    // we don't want to normalize when there is already active signal RX
    if(IsPeakOverLevel() && on)
      return;

    if(on) {
      for(uint8_t i = 0; i < ARRAY_SIZE(rssiHistory); i++)
      {
        gainOffset[i] = peak.rssi - rssiHistory[i];
      }
      isNormalizationApplied = true;
    }
    else {
      memset(gainOffset, 0, sizeof(gainOffset));
      isNormalizationApplied = false;
    }
    RelaunchScan();
  }

  void Attenuate(uint8_t amount)
  {
    // attenuate doesn't work with more than 128 samples,
    // since we select max rssi in such mode ignoring attenuation
     if(scanInfo.measurementsCount > 128)
      return;

    // idea: consider amount to be 10% of rssiMax-rssiMin
    if(attenuationOffset[peak.i] < MAX_ATTENUATION){
      attenuationOffset[peak.i] += amount;
      isAttenuationApplied = true;

      ResetPeak();
      ResetScanStats();
    }
    
  }
#endif