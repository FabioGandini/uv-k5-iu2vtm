/* Original work Copyright 2023 Dual Tachyon
 * https://github.com/DualTachyon
 *
 * Modified work Copyright 2024 kamilsss655
 * https://github.com/kamilsss655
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

#include <string.h>
#include <stdlib.h>  // abs()

#include "app/chFrScanner.h"
#include "app/dtmf.h"
#include "bitmaps.h"
#include "board.h"
#include "driver/bk4819.h"
#include "driver/st7565.h"
#include "font.h"
#include "external/printf/printf.h"
#include "functions.h"
#include "helper/battery.h"
#include "misc.h"
#include "radio.h"
#include "settings.h"
#include "ui/helper.h"
#include "ui/inputbox.h"
#include "ui/main.h"
#include "ui/ui.h"


// ***************************************************************************
//
// Screen: 3 columns, always in the same place.
//   0..28   channel number (black box = the VFO that transmits), modulation, power, offset
//   32..    channel name and frequency, white on black in the VFO that receives
//   ..125   scan list, bandwidth
// VFO A above, VFO B below, the signal (or microphone) level between them.

#define X_CENTER 32
#define X_RIGHT  125

static uint8_t gBandY = 24;     // row of the level

static bool IsRx(void)
{
	return gCurrentFunction == FUNCTION_RECEIVE ||
	       gCurrentFunction == FUNCTION_MONITOR ||
	       gCurrentFunction == FUNCTION_INCOMING;
}

#if defined ENABLE_AUDIO_BAR || defined ENABLE_RSSI_BAR

// empty the row of the level and draw it: 13 boxes, full up to the level, with a wider
// space after S9
static void DrawLevelBar(const char *label, unsigned int level)
{
	for (unsigned int x = 0; x < LCD_WIDTH; x++)
	{
		const unsigned int y = (x < X_CENTER - 3) ? 24 : gBandY;
		UI_DrawColumn(x, y, 0x7F, false);
		UI_DrawColumn(x, y, 0x7F, true);
	}

	UI_PrintLabel(label, 0, 24, true);

	for (unsigned int i = 0; i < 13; i++)
		for (unsigned int j = 0; j < 4; j++)
			UI_DrawColumn(X_CENTER + i * 5 + ((i < 9) ? 0 : 2) + j, gBandY, (i < level || j == 0 || j == 3) ? 0x7F : 0x41, false);
}
#endif

#ifdef ENABLE_AUDIO_BAR

unsigned int sqrt16(unsigned int value)
{	// return square root of 'value'
	unsigned int shift = 16;         // number of bits supplied in 'value' .. 2 ~ 32
	unsigned int bit   = 1u << --shift;
	unsigned int sqrti = 0;
	while (bit)
	{
		const unsigned int temp = ((sqrti << 1) | bit) << shift--;
		if (value >= temp) {
			value -= temp;
			sqrti |= bit;
		}
		bit >>= 1;
	}
	return sqrti;
}

void UI_DisplayAudioBar(void)
{
	if(gLowBattery && !gLowBatteryConfirmed)
		return;

	if (gCurrentFunction != FUNCTION_TRANSMIT ||
		gScreenToDisplay != DISPLAY_MAIN
	#ifdef ENABLE_DTMF_CALLING
		|| gDTMF_CallState != DTMF_CALL_STATE_NONE
	#endif
		)
	{
		return;  // screen is in use
	}
			
	#if defined(ENABLE_ALARM) || defined(ENABLE_TX1750)
		if (gAlarmState != ALARM_STATE_OFF)
			return;
	#endif
	const unsigned int voice_amp  = BK4819_GetVoiceAmplitudeOut();  // 15:0

	// make non-linear to make more sensitive at low values
	const unsigned int level      = MIN(voice_amp * 8, 65535u);
	const unsigned int sqrt_level = MIN(sqrt16(level), 124u);
	uint8_t bars = 13 * sqrt_level / 124;

	DrawLevelBar("TX", bars);

	if (gCurrentFunction == FUNCTION_TRANSMIT)
		ST7565_BlitFullScreen();

}
#endif


static void DisplayRSSIBar(const int16_t rssi, const bool now)
{
#if defined(ENABLE_RSSI_BAR)
	if (center_line == CENTER_LINE_RSSI) {
		char str[8];

		if (gEeprom.KEY_LOCK && gKeypadLocked > 0)
			return;     // display is in use

		if (gCurrentFunction == FUNCTION_TRANSMIT ||
			gScreenToDisplay != DISPLAY_MAIN
#ifdef ENABLE_DTMF_CALLING
			|| gDTMF_CallState != DTMF_CALL_STATE_NONE
#endif
			)
			return;     // display is in use

		const sLevelAttributes sLevelAtt  = GetSLevelAttributes(rssi, gRxVfo->freq_config_RX.Frequency);
		const uint8_t          overS9Bars = MIN(sLevelAtt.over/10, 4);

		sprintf(str, overS9Bars ? "+%d" : "S%d", overS9Bars ? sLevelAtt.over : sLevelAtt.sLevel);
		DrawLevelBar(str, sLevelAtt.sLevel + overS9Bars);

		sprintf(str, "%d", sLevelAtt.dBmRssi);
		UI_PrintLabelRight(str, X_RIGHT, gBandY);
	}
#endif

	if (now)
		ST7565_BlitFullScreen();
}


void UI_UpdateRSSI(const int16_t rssi, const int vfo)
{
	(void)vfo;  // unused
	
	// optional larger RSSI dBm, S-point and bar level

	if (IsRx())
		DisplayRSSIBar(rssi, true);
}

// ***************************************************************************

// 14 pixel digits, for a VFO that shows only the frequency. The last 2 small
static void PrintBigFrequency(const char *s, unsigned int y)
{
	unsigned int x = X_CENTER;
	for (; s[2]; s++)
	{
		unsigned int c = *s;
		if (c == '.')
		{
			for (unsigned int i = 0; i < 3; i++)
				UI_DrawColumn(x++, y, 0x3000, false);
			continue;
		}
		c = (c == '-') ? 10 : c - '0';
		if (c <= 10)
			for (unsigned int i = 0; i < 10; i++)
				UI_DrawColumn(x + 1 + i, y, (gFontBigDigits[c][i] | gFontBigDigits[c][i + 10] << 8) >> 1, false);
		x += 13;
	}
	UI_PrintLabel(s, x + 1, y + 7, false);
}

// under the name: the last 2 digits only when they are not 0
static void PrintFrequency(uint32_t frequency, unsigned int y, unsigned int gap)
{
	char s[12];
	sprintf(s, "%u.%03u", frequency / 100000, (frequency % 100000) / 100);
	const unsigned int x = UI_PrintName(s, X_CENTER, y, gap, false);
	sprintf(s, "%02u", frequency % 100);
	if (frequency % 100)
		UI_PrintLabel(s, x, y + 3, false);
}

// between the VFO while waiting: squelch, step and tone of the main one (the same on the K1)
static void DrawDetails(void)
{
	char                 s[16];
	const VFO_Info_t    *vfo     = &gEeprom.VfoInfo[gEeprom.TX_VFO];
	const FREQ_Config_t *pConfig = vfo->pRX;

	sprintf(s, "SQ%u", gEeprom.SQUELCH_LEVEL);
	UI_PrintLabel(s, 0, 24, false);

	sprintf(s, "STEP %u.%02u", vfo->StepFrequency / 100, vfo->StepFrequency % 100);
	if (vfo->StepFrequency % 100 == 0)
		s[strlen(s) - 3] = 0;
	UI_PrintLabel(s, X_CENTER + 1, 24, false);

	if (pConfig->CodeType == CODE_TYPE_OFF)
		return;
	if (pConfig->CodeType == CODE_TYPE_CONTINUOUS_TONE)
		sprintf(s, "%u.%u", CTCSS_Options[pConfig->Code] / 10, CTCSS_Options[pConfig->Code] % 10);
	else
		sprintf(s, "%03o%c", DCS_Options[pConfig->Code], (pConfig->CodeType == CODE_TYPE_DIGITAL) ? 'N' : 'I');
	UI_PrintLabelRight(s, X_RIGHT, 24);
}

void UI_DisplayMain(void)
{
	static uint32_t    lastRxFrequency;
	char               String[22];
	unsigned int       vfo_num;

	center_line = CENTER_LINE_NONE;

	// clear the screen
	memset(gFrameBuffer, 0, sizeof(gFrameBuffer));

	if(gLowBattery && !gLowBatteryConfirmed) {
		UI_DisplayPopup("LOW BATTERY");
		ST7565_BlitFullScreen();
		return;
	}

	if (gEeprom.KEY_LOCK && gKeypadLocked > 0)
	{	// tell user how to unlock the keyboard
		UI_PrintString("Long press #", 0, LCD_WIDTH, 1, 8);
		UI_PrintString("to unlock",    0, LCD_WIDTH, 3, 8);
		ST7565_BlitFullScreen();
		return;
	}
							
	unsigned int activeTxVFO = gRxVfoIsActive ? gEeprom.RX_VFO : gEeprom.TX_VFO;

	const bool rx = IsRx();
	if (rx)
		lastRxFrequency = gEeprom.VfoInfo[gEeprom.RX_VFO].pRX->Frequency;

	// 1 empty pixel between the level and the white on black VFO
	gBandY = (rx && gEeprom.RX_VFO == 0) ? 25 : 24;

	for (vfo_num = 0; vfo_num < 2; vfo_num++)
	{
		const unsigned int y         = (vfo_num == 0) ? 1 : 33;
		const VFO_Info_t  *vfo       = &gEeprom.VfoInfo[vfo_num];
		const unsigned int channel   = gEeprom.ScreenChannel[vfo_num];
		const bool         isMainVFO = (vfo_num == gEeprom.TX_VFO);
		const bool         isActive  = (vfo_num == activeTxVFO);
		const bool         isTx      = (gCurrentFunction == FUNCTION_TRANSMIT && isActive);
		const bool         inputting = (gInputBoxIndex > 0 && isMainVFO);
		unsigned int       x;

		if (!isActive)
		{
#ifdef ENABLE_SCAN_RANGES
			if(gScanRangeStart) {
				UI_PrintLabel("SCAN", 0, y + 3, false);
				UI_PrintLabel("RNG",  0, y + 15, false);
				PrintFrequency(gScanRangeStart, y, 2);
				PrintFrequency(gScanRangeStop, y + 12, 2);
				continue;
			}
#endif

			if (
#ifdef ENABLE_DTMF_CALLING
				gDTMF_CallState != DTMF_CALL_STATE_NONE || gDTMF_IsTx || 
#endif				
				gDTMF_InputMode)
			{	// show DTMF stuff
#ifdef ENABLE_DTMF_CALLING
				char Contact[16];

				if (!gDTMF_InputMode)
				{

					memset(Contact, 0, sizeof(Contact));
					if (gDTMF_CallState == DTMF_CALL_STATE_CALL_OUT)
						strcpy(String, (gDTMF_State == DTMF_STATE_CALL_OUT_RSP) ? "CALL OUT(RSP)" : "CALL OUT");
					else
					if (gDTMF_CallState == DTMF_CALL_STATE_RECEIVED || gDTMF_CallState == DTMF_CALL_STATE_RECEIVED_STAY)
						sprintf(String, "CALL FRM:%s", (DTMF_FindContact(gDTMF_Caller, Contact)) ? Contact : gDTMF_Caller);
					else
					if (gDTMF_IsTx)
						strcpy(String, (gDTMF_State == DTMF_STATE_TX_SUCC) ? "DTMF TX(SUCC)" : "DTMF TX");
				}
				else
#endif				
				{
					sprintf(String, ">%s", gDTMF_InputBox);
				}
				UI_PrintString(String, 2, 0, vfo_num * 4, 8);
#ifdef ENABLE_DTMF_CALLING
				memset(String,  0, sizeof(String));
				if (!gDTMF_InputMode) {
					memset(Contact, 0, sizeof(Contact));
					if (gDTMF_CallState == DTMF_CALL_STATE_CALL_OUT)
						sprintf(String, ">%s", (DTMF_FindContact(gDTMF_String, Contact)) ? Contact : gDTMF_String);
					else
					if (gDTMF_CallState == DTMF_CALL_STATE_RECEIVED || gDTMF_CallState == DTMF_CALL_STATE_RECEIVED_STAY)
						sprintf(String, ">%s", (DTMF_FindContact(gDTMF_Callee, Contact)) ? Contact : gDTMF_Callee);
					else
					if (gDTMF_IsTx)
						sprintf(String, ">%s", gDTMF_String);
				}

				UI_PrintString(String, 2, 0, 2 + (vfo_num * 4), 8);
#endif
				center_line = CENTER_LINE_IN_USE;
				continue;
			}
		}

		// ************ left: channel number or band. In a black box the VFO that
		// transmits, underlined the one that would answer now with the PTT

		if (IS_MR_CHANNEL(channel))
		{
			if (inputting)
				sprintf(String, "%.3s", INPUTBOX_GetAscii());
			else
				sprintf(String, "%u", channel + 1);
		}
		else
			sprintf(String, "F%u%s", 1 + channel - FREQ_CHANNEL_FIRST, (vfo->pRX->Frequency < 100000000) ? "" : "+");

		x = UI_PrintName(String, LCD_WIDTH, y, 2, false) - LCD_WIDTH - 2;
		UI_PrintName(String, (x < 27) ? (27 - x) / 2 : 0, y, 2, false);

		if ((gCurrentFunction == FUNCTION_TRANSMIT) ? isActive : isMainVFO)
		{
			for (x = 0; x < 27; x++)
				UI_DrawColumn(x, y - 1, (x == 0 || x == 26) ? 0x7FE : 0xFFF, true);
		}
		else if (isActive)
			for (x = 0; x < 27; x++)
				UI_DrawColumn(x, y, 0x1800, false);

		// the last VFO that received
		if (!rx && gCurrentFunction != FUNCTION_TRANSMIT && lastRxFrequency == vfo->pRX->Frequency)
			for (x = 0; x < 3; x++)
				UI_DrawColumn(28 + x, y + 3, (0x040A11u >> (8 * x)) & 0xFF, false);

		// ************ center: name and frequency

		unsigned int state = VfoState[vfo_num];

#ifdef ENABLE_ALARM
		if (isTx && gAlarmState == ALARM_STATE_ALARM)
			state = VFO_STATE_ALARM;
#endif

		const uint32_t frequency = isTx ? vfo->pTX->Frequency : vfo->pRX->Frequency;
		const bool     isGigaF   = frequency >= 100000000;
		const char    *name      = NULL;

		if (state != VFO_STATE_NORMAL)
			name = STR_Pick("\0BUSY\0BAT LOW\0TX DISABLE\0TIMEOUT\0ALARM\0VOLT HIGH", state);
		else if (IS_MR_CHANNEL(channel) && gEeprom.CHANNEL_DISPLAY_MODE != MDF_FREQUENCY)
		{
			String[0] = 0;
			if (gEeprom.CHANNEL_DISPLAY_MODE != MDF_CHANNEL)
				SETTINGS_FetchChannelName(String, channel);
			if (String[0] == 0)     // no channel name, show the channel number instead
				sprintf(String, "CH-%03u", channel + 1);
			name = String;
		}

		// reverse and scan list, beside the name
		bool       scrambler = vfo->SCRAMBLING_TYPE > 0 && gSetting_ScrambleEnable;
		char       right[8];
		{
			char *p = right;
			if (vfo->FrequencyReverse)
				*p++ = 'R';
			*p = 0;
			if (IS_MR_CHANNEL(channel) && gMR_ChannelAttributes[channel].scanlist > 0)
				sprintf(p, "%u", gMR_ChannelAttributes[channel].scanlist);
		}
		bool below = false;     // the name takes the row: they go beside the bandwidth

		if (name != NULL)
		{	// the name is bold while waiting. White on black it already looks heavier: normal.
			// The letters are closer only when a long name does not fit
			const unsigned int gap = (UI_PrintName(name, LCD_WIDTH, y, 2, false) > LCD_WIDTH + 96) ? 1 : 2;
			x     = UI_PrintName(name, LCD_WIDTH, y, gap, false) - LCD_WIDTH;
			below = (right[0] || scrambler) && x > ((scrambler || right[1]) ? 80 : 86);
			if (below && scrambler)
			{	// S instead of SCR
				memmove(right + 1, right, sizeof(right) - 1);
				right[0]  = 'S';
				scrambler = false;
			}
			UI_PrintName(name, X_CENTER, y, gap, !(rx && gEeprom.RX_VFO == vfo_num));
			if (state != VFO_STATE_NORMAL || gEeprom.CHANNEL_DISPLAY_MODE == MDF_NAME_FREQ)
				PrintFrequency(frequency, y + 12, (below && frequency % 100) ? 1 : 2);
		}
		else
		{
			if (inputting && !IS_MR_CHANNEL(channel))
			{	// user entering a frequency
				const char *ascii = INPUTBOX_GetAscii();
				sprintf(String, "%.*s.%.3s  ", 3 + isGigaF, ascii, ascii + 3 + isGigaF);
			}
			else
				sprintf(String, "%3u.%05u", frequency / 100000, frequency % 100000);

			if (isGigaF)
				UI_PrintName(String, X_CENTER, y, 2, false);
			else
				PrintBigFrequency(String, y);
		}

		// ************ left, below: modulation or tone, power, offset

		const FREQ_Config_t *pConfig = isTx ? vfo->pTX : vfo->pRX;
		const char          *mod     = STR_Pick(gModulationStr, vfo->Modulation);
		if (vfo->Modulation == MODULATION_FM && pConfig->CodeType != CODE_TYPE_OFF && pConfig->CodeType <= CODE_TYPE_REVERSE_DIGITAL)
			mod = STR_Pick("\0CT\0DCS\0DCR", pConfig->CodeType);
		x = UI_PrintLabel(mod, 0, y + 15, false);
		x = (x < 18) ? 15 : 19;     // 2 or 3 letters

		String[1] = '\0';
		if (vfo->OUTPUT_POWER < 3)
		{
			String[0] = "LMH"[vfo->OUTPUT_POWER];
			UI_PrintLabel(String, x, y + 15, false);
		}
		if (vfo->freq_config_RX.Frequency != vfo->freq_config_TX.Frequency && vfo->TX_OFFSET_FREQUENCY_DIRECTION < 3)
		{
			String[0] = " +-"[vfo->TX_OFFSET_FREQUENCY_DIRECTION];
			UI_PrintLabel(String, x + 6, y + 15, false);
		}

		// ************ right: scrambler, reverse and scan list, bandwidth.
		// The big digits take the row: with them these are below, in the center

		if (scrambler)
			GUI_DisplaySmallest("SCR", name ? 114 : 58, name ? y - 1 : y + 16, false, true);

		{
			const char *bw = STR_Pick(bwNames, vfo->CHANNEL_BANDWIDTH);
			while (*bw == ' ')
				bw++;
			// beside the scan list there is place for 3 characters: 12k is 12.5k, 8k 8.33k, 6k 6.25k
			sprintf(String, below ? "%.*sk" : "%.*s", below ? ((bw[1] >= '0' && bw[1] <= '9') ? 2 : 1) : 5, bw);
			UI_PrintLabelRight(String, X_RIGHT, y + 15);
			x = UI_PrintLabel(String, LCD_WIDTH, y, false) - LCD_WIDTH;
		}

		if (name == NULL)
			UI_PrintLabel(right, X_CENTER + 2, y + 15, false);
		else if (!below)
			UI_PrintLabelRight(right, X_RIGHT, y + (scrambler ? 5 : 3));
		else
			UI_PrintLabelRight(right, X_RIGHT - 2 - x, y + 15);

		// ************ white on black the VFO that is receiving

		if (rx && gEeprom.RX_VFO == vfo_num && state == VFO_STATE_NORMAL)
			for (x = X_CENTER - 2; x < LCD_WIDTH; x++)
				UI_DrawColumn(x, y - 1, 0xFFFFFF, true);
	}

	if (gCurrentFunction == FUNCTION_TRANSMIT && center_line == CENTER_LINE_NONE)
		UI_PrintLabel("TX", 0, 24, true);

	if (center_line == CENTER_LINE_NONE)
	{	// we're free to use the middle line

#ifdef ENABLE_AUDIO_BAR
		if (gCurrentFunction == FUNCTION_TRANSMIT) {
			center_line = CENTER_LINE_AUDIO_BAR;
			UI_DisplayAudioBar();
		}
		else
#endif

#ifdef ENABLE_RSSI_BAR
		if (rx) {
			center_line = CENTER_LINE_RSSI;
			DisplayRSSIBar(gCurrentRSSI[gEeprom.RX_VFO], false);
		}
		else
#endif
		if (rx || gCurrentFunction == FUNCTION_FOREGROUND || gCurrentFunction == FUNCTION_POWER_SAVE)
		{
			#if 1
				if (gSetting_live_DTMF_decoder && gDTMF_RX_live[0] != 0)
				{	// show live DTMF decode
					const unsigned int len = strlen(gDTMF_RX_live);
					const unsigned int idx = (len > (17 - 5)) ? len - (17 - 5) : 0;  // limit to last 'n' chars

					if (gScreenToDisplay != DISPLAY_MAIN
#ifdef ENABLE_DTMF_CALLING
						|| gDTMF_CallState != DTMF_CALL_STATE_NONE
#endif
						)
						return;
						
					center_line = CENTER_LINE_DTMF_DEC;
					
					strcpy(String, "DTMF ");
					strcat(String, gDTMF_RX_live + idx);
					UI_PrintStringSmall(String, 2, 0, 3);
				}
			#else
				if (gSetting_live_DTMF_decoder && gDTMF_RX_index > 0)
				{	// show live DTMF decode
					const unsigned int len = gDTMF_RX_index;
					const unsigned int idx = (len > (17 - 5)) ? len - (17 - 5) : 0;  // limit to last 'n' chars

					if (gScreenToDisplay != DISPLAY_MAIN ||
						gDTMF_CallState != DTMF_CALL_STATE_NONE)
						return;

					center_line = CENTER_LINE_DTMF_DEC;
					
					strcpy(String, "DTMF ");
					strcat(String, gDTMF_RX + idx);
					UI_PrintStringSmall(String, 2, 0, 3);
				}
			#endif
		}
	}

	if (center_line == CENTER_LINE_NONE && gCurrentFunction != FUNCTION_TRANSMIT)
		DrawDetails();

	ST7565_BlitFullScreen();
}

// ***************************************************************************
