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

#include <stddef.h>
#include <string.h>

#ifdef ENABLE_FMRADIO
	#include "app/fm.h"
#endif
#include "driver/eeprom.h"
#include "driver/uart.h"
#include "driver/bk4819.h"
#include "misc.h"
#include "settings.h"
#include "board.h"
#include "dcs.h"
#include "driver/bk4819.h"
#include "helper/battery.h"
#include "ui/menu.h"

#ifdef ENABLE_ENCRYPTION
	#include "helper/crypto.h"
#endif

EEPROM_Config_t gEeprom;

// The settings that are an uint8_t of gEeprom: where they are in the EEPROM,
// how many values are valid (0 = all) and the default for the invalid ones.
// This table is used both to load and to save: a new setting is a new line.
#define EE_BASE 0x0E70
#define EE_SIZE 0x00D8
#define EE(addr, field, count, def) {(addr) - EE_BASE, offsetof(EEPROM_Config_t, field), count, def}

static const struct {
	uint8_t addr;
	uint8_t var;
	uint8_t count;
	uint8_t def;
} Settings[] = {
	// saved by SETTINGS_SaveVfoIndices()
	EE(0x0E80, ScreenChannel[0],            FREQ_CHANNEL_LAST + 1, FREQ_CHANNEL_FIRST + BAND6_400MHz),
	EE(0x0E83, ScreenChannel[1],            FREQ_CHANNEL_LAST + 1, FREQ_CHANNEL_FIRST + BAND6_400MHz),
	EE(0x0E81, MrChannel[0],                MR_CHANNEL_LAST + 1,   MR_CHANNEL_FIRST),
	EE(0x0E84, MrChannel[1],                MR_CHANNEL_LAST + 1,   MR_CHANNEL_FIRST),
	EE(0x0E82, FreqChannel[0],              FREQ_CHANNEL_LAST + 1, FREQ_CHANNEL_FIRST + BAND6_400MHz),
	EE(0x0E85, FreqChannel[1],              FREQ_CHANNEL_LAST + 1, FREQ_CHANNEL_FIRST + BAND6_400MHz),
	#define VFO_INDICES 6

	// saved by SETTINGS_SaveSettings()
	EE(0x0E70, CHAN_1_CALL,                 MR_CHANNEL_LAST + 1,   MR_CHANNEL_FIRST),
	EE(0x0E71, SQUELCH_LEVEL,               10, 1),
	EE(0x0E72, TX_TIMEOUT_TIMER,            11, 1),
	EE(0x0E74, KEY_LOCK,                     2, false),
#ifdef ENABLE_VOX
	EE(0x0E75, VOX_SWITCH,                   2, false),
	EE(0x0E76, VOX_LEVEL,                   10, 1),
#endif
	EE(0x0E77, MIC_SENSITIVITY,              5, 4),
	EE(0x0E79, CHANNEL_DISPLAY_MODE,         4, MDF_FREQUENCY),
	EE(0x0E7A, CROSS_BAND_RX_TX,             3, CROSS_BAND_OFF),
	EE(0x0E7B, BATTERY_SAVE,                 5, 4),
	EE(0x0E7C, DUAL_WATCH,                   3, DUAL_WATCH_CHAN_A),
	EE(0x0E7D, BACKLIGHT_TIME,               BACKLIGHT_TIME_MAX + 1, 3),
	EE(0x0E7F, VFO_OPEN,                     2, true),
	EE(0x0E91, KEY_1_SHORT_PRESS_ACTION,     ACTION_OPT_LEN, ACTION_OPT_MONITOR),
	EE(0x0E92, KEY_1_LONG_PRESS_ACTION,      ACTION_OPT_LEN, ACTION_OPT_FLASHLIGHT),
	EE(0x0E93, KEY_2_SHORT_PRESS_ACTION,     ACTION_OPT_LEN, ACTION_OPT_SCAN),
	EE(0x0E94, KEY_2_LONG_PRESS_ACTION,      ACTION_OPT_LEN, ACTION_OPT_NONE),
	EE(0x0E95, SCAN_RESUME_MODE,             3, SCAN_RESUME_CO),
	EE(0x0E96, AUTO_KEYPAD_LOCK,             2, false),
	EE(0x0E97, POWER_ON_DISPLAY_MODE,        4, POWER_ON_DISPLAY_MODE_VOLTAGE),
#ifdef ENABLE_VOX
	EE(0x0EA0, VOX_DELAY,                   11, 4),
#endif
	EE(0x0EA1, RX_AGC,                       RX_AGC_LEN, RX_AGC_SLOW),
	EE(0x0EA3, MESSENGER_CONFIG,             0, 0),
#if defined(ENABLE_ALARM) || defined(ENABLE_TX1750)
	EE(0x0EA8, ALARM_MODE,                   2, ALARM_MODE_SITE),
#endif
	EE(0x0EA9, ROGER,                        3, ROGER_MODE_OFF),
	EE(0x0EAB, TX_VFO,                       2, 0),
	EE(0x0EAC, BATTERY_TYPE,                 BATTERY_TYPE_UNKNOWN, BATTERY_TYPE_1600_MAH),
	EE(0x0EAD, SQL_TONE,                     ARRAY_SIZE(CTCSS_Options), 50),
	EE(0x0ED0, DTMF_SIDE_TONE,               2, true),
	EE(0x0ED5, DTMF_PRELOAD_TIME,            101, 30),
	EE(0x0ED6, DTMF_FIRST_CODE_PERSIST_TIME, 101, 10),
	EE(0x0ED7, DTMF_HASH_CODE_PERSIST_TIME,  101, 10),
	EE(0x0ED8, DTMF_CODE_PERSIST_TIME,       101, 10),
	EE(0x0ED9, DTMF_CODE_INTERVAL_TIME,      101, 10),
	EE(0x0F18, SCAN_LIST_DEFAULT,            16, 0),
	EE(0x0F19, SCAN_LIST_ENABLED[0],         2, false),
	EE(0x0F1A, SCANLIST_PRIORITY_CH1[0],     0, 0),
	EE(0x0F1B, SCANLIST_PRIORITY_CH2[0],     0, 0),
	EE(0x0F1C, SCAN_LIST_ENABLED[1],         2, false),
	EE(0x0F1D, SCANLIST_PRIORITY_CH1[1],     0, 0),
	EE(0x0F1E, SCANLIST_PRIORITY_CH2[1],     0, 0),
	EE(0x0F40, SET_F_LOCK,                   F_LOCK_LEN, F_LOCK_DEF),
	EE(0x0F41, SET_350TX,                    2, false),
	EE(0x0F43, SET_200TX,                    2, false),
	EE(0x0F44, SET_500TX,                    2, false),
	EE(0x0F45, SET_350EN,                    2, true),
	EE(0x0F46, SET_ScrambleEnable,           2, true),
};

// a DTMF code of up to 16 characters padded with 0x00 or 0xFF
static void LoadDtmf(char *dst, const uint8_t *src, const char *def)
{
	unsigned int i;
	for (i = 0; i < 16 && src[i] != 0 && src[i] != 0xFF; i++)
	{
		if (DTMF_GetCode(src[i]) < 0)
		{
			i = 0;
			break;
		}
		dst[i] = src[i];
	}
	dst[i] = 0;
	if (i == 0)
		strcpy(dst, def);
}

void SETTINGS_Load(void)
{
	uint8_t d[EE_SIZE];
#define D(addr) d[(addr) - EE_BASE]

	EEPROM_ReadBuffer(EE_BASE, d, sizeof(d));

	for (unsigned int i = 0; i < ARRAY_SIZE(Settings); i++)
	{
		const uint8_t v = d[Settings[i].addr];
		((uint8_t *)&gEeprom)[Settings[i].var] =
			(v < Settings[i].count || Settings[i].count == 0) ? v : Settings[i].def;
	}

	for (unsigned int i = 0; i < 2; i++)
		if (IS_MR_CHANNEL(gEeprom.FreqChannel[i]))
			gEeprom.FreqChannel[i] = FREQ_CHANNEL_FIRST + BAND6_400MHz;

	// two values in one byte
	gEeprom.BACKLIGHT_MAX = MIN(D(0x0E78) & 0xF, 10);
	gEeprom.BACKLIGHT_MIN = D(0x0E78) >> 4;
	if (gEeprom.BACKLIGHT_MIN >= gEeprom.BACKLIGHT_MAX)
		gEeprom.BACKLIGHT_MIN = 0;

	gEeprom.BEEP_CONTROL            = D(0x0E90) & 1u;
	gEeprom.KEY_M_LONG_PRESS_ACTION = ((D(0x0E90) >> 1) < ACTION_OPT_LEN) ? D(0x0E90) >> 1 : ACTION_OPT_NONE;

	gSetting_live_DTMF_decoder  = (D(0x0F47) >> 1) & 1u;
	gSetting_battery_text       = MIN((D(0x0F47) >> 2) & 3u, 2u);
	gSetting_backlight_on_tx_rx = (D(0x0F47) >> 6) & 3u;

	#ifdef ENABLE_FMRADIO
		memcpy(&gEeprom.FM_FrequencyPlaying, &D(0x0E88), 2);
		if (gEeprom.FM_FrequencyPlaying < FM_RADIO_MIN_FREQ || gEeprom.FM_FrequencyPlaying > FM_RADIO_MAX_FREQ)
			gEeprom.FM_FrequencyPlaying = FM_RADIO_MIN_FREQ;
	#endif

	memcpy(&gEeprom.RX_OFFSET, &D(RX_OFFSET_ADDR), 4);
	if (gEeprom.RX_OFFSET > RX_OFFSET_MAX)
		gEeprom.RX_OFFSET = 0;

	#ifdef ENABLE_PWRON_PASSWORD
		// The password is stored together with its complement: without it, it's
		// something left there by another firmware, that could lock the radio.
		uint32_t pw[2];
		memcpy(pw, &D(0x0E98), sizeof(pw));
		gEeprom.POWER_ON_PASSWORD = pw[0];
		if (pw[0] > PASSWORD_OFF || pw[1] != ~pw[0])
			gEeprom.POWER_ON_PASSWORD = PASSWORD_OFF;
	#endif

	LoadDtmf(gEeprom.DTMF_UP_CODE,   &D(0x0EF8), "12345");
	LoadDtmf(gEeprom.DTMF_DOWN_CODE, &D(0x0F08), "54321");

	#ifdef ENABLE_ENCRYPTION
		memcpy(gEeprom.ENC_KEY, &D(0x0F30), sizeof(gEeprom.ENC_KEY));
	#endif

	if (!gEeprom.VFO_OPEN)
	{
		gEeprom.ScreenChannel[0] = gEeprom.MrChannel[0];
		gEeprom.ScreenChannel[1] = gEeprom.MrChannel[1];
	}

	#ifdef ENABLE_MESSENGER
		// messenger callsign (written by CHIRP)
		EEPROM_ReadBuffer(0x1D08, gEeprom.CALLSIGN, sizeof(gEeprom.CALLSIGN));
	#endif

	// 0D60..0E27
	EEPROM_ReadBuffer(0x0D60, gMR_ChannelAttributes, sizeof(gMR_ChannelAttributes));
	for (unsigned int i = 0; i < ARRAY_SIZE(gMR_ChannelAttributes); i++)
	{
		ChannelAttributes_t *att = &gMR_ChannelAttributes[i];
		if (att->__val == 0xff)
		{
			att->__val = 0;
			att->band  = 0xf;
		}
	}

	#ifdef ENABLE_SPECTRUM_SHOW_CHANNEL_NAME
		BOARD_gMR_LoadChannels();
	#endif
}

// copy the lines first..last-1 of the table and write the blocks that changed.
// The bytes of the EEPROM that are not used by this firmware are left alone.
static void Save(unsigned int first, unsigned int last)
{
	uint8_t d[EE_SIZE];
	uint8_t old[EE_SIZE];

	EEPROM_ReadBuffer(EE_BASE, old, sizeof(old));
	memcpy(d, old, sizeof(d));

	for (unsigned int i = first; i < last; i++)
		d[Settings[i].addr] = ((uint8_t *)&gEeprom)[Settings[i].var];

	if (first > 0)
	{
		D(0x0E78) = (gEeprom.BACKLIGHT_MIN << 4) + gEeprom.BACKLIGHT_MAX;
		D(0x0E90) = (gEeprom.KEY_M_LONG_PRESS_ACTION << 1) | gEeprom.BEEP_CONTROL;
		D(0x0F47) = (D(0x0F47) & 0x31)
			| (gSetting_live_DTMF_decoder << 1)
			| (gSetting_battery_text << 2)
			| (gSetting_backlight_on_tx_rx << 6);

		#ifdef ENABLE_FMRADIO
			memcpy(&D(0x0E88), &gEeprom.FM_FrequencyPlaying, 2);
		#endif
		memcpy(&D(RX_OFFSET_ADDR), &gEeprom.RX_OFFSET, 4);
		#ifdef ENABLE_PWRON_PASSWORD
			const uint32_t pw[2] = {gEeprom.POWER_ON_PASSWORD, ~gEeprom.POWER_ON_PASSWORD};
			memcpy(&D(0x0E98), pw, sizeof(pw));
			D(0x0EA2) = 0;   // wrong attempts of the other firmwares: with 3 they erase the radio
		#endif
		#ifdef ENABLE_ENCRYPTION
			memcpy(&D(0x0F30), gEeprom.ENC_KEY, sizeof(gEeprom.ENC_KEY));
			gRecalculateEncKey = true;
		#endif
	}

	for (unsigned int i = 0; i < EE_SIZE; i += 8)
		if (memcmp(d + i, old + i, 8) != 0)
			EEPROM_WriteBuffer(EE_BASE + i, d + i, true);
}

void SETTINGS_SaveVfoIndices(void)
{
	Save(0, VFO_INDICES);
}

void SETTINGS_SaveSettings(void)
{
	Save(VFO_INDICES, ARRAY_SIZE(Settings));
}

void SETTINGS_SaveChannel(uint8_t Channel, uint8_t VFO, const VFO_Info_t *pVFO, uint8_t Mode)
{
	#ifdef ENABLE_NOAA
		if (!IS_NOAA_CHANNEL(Channel))
	#endif
	{
		uint16_t OffsetVFO = Channel * 16;

		if (!IS_MR_CHANNEL(Channel))
		{	// it's a VFO, not a channel
			OffsetVFO  = (VFO == 0) ? 0x0C80 : 0x0C90;
			OffsetVFO += (Channel - FREQ_CHANNEL_FIRST) * 32;
		}

		if (Mode >= 2 || !IS_MR_CHANNEL(Channel))
		{	// copy VFO to a channel

			uint8_t State[8];

			((uint32_t *)State)[0] = pVFO->freq_config_RX.Frequency;
			((uint32_t *)State)[1] = pVFO->TX_OFFSET_FREQUENCY;
			EEPROM_WriteBuffer(OffsetVFO + 0, State, true);

			State[0] =  pVFO->freq_config_RX.Code;
			State[1] =  pVFO->freq_config_TX.Code;
			State[2] = (pVFO->freq_config_TX.CodeType << 4) | pVFO->freq_config_RX.CodeType;
			State[3] = (pVFO->Modulation << 4) | pVFO->TX_OFFSET_FREQUENCY_DIRECTION;
			State[4] = 0
				| (pVFO->BUSY_CHANNEL_LOCK << 4)
				| (pVFO->OUTPUT_POWER      << 2)
				| ((pVFO->CHANNEL_BANDWIDTH != BK4819_FILTER_BW_WIDE) << 1)
				| (pVFO->FrequencyReverse  << 0);
			if(pVFO->CHANNEL_BANDWIDTH != BK4819_FILTER_BW_WIDE)
				State[4] |= ((pVFO->CHANNEL_BANDWIDTH - 1) << 5);
			State[5] = ((pVFO->DTMF_PTT_ID_TX_MODE & 7u) << 1)
#ifdef ENABLE_DTMF_CALLING
				| ((pVFO->DTMF_DECODING_ENABLE & 1u) << 0)
#endif
			;
			State[6] =  pVFO->STEP_SETTING;
			State[7] =  pVFO->SCRAMBLING_TYPE;
			EEPROM_WriteBuffer(OffsetVFO + 8, State, true);

			SETTINGS_UpdateChannel(Channel, pVFO, true);

			if (IS_MR_CHANNEL(Channel))
			{	// it's a memory channel

				#ifndef ENABLE_KEEP_MEM_NAME
					// clear/reset the channel name
					SETTINGS_SaveChannelName(Channel, "");
				#else
					if (Mode >= 3) {
						SETTINGS_SaveChannelName(Channel, pVFO->Name);

						#ifdef ENABLE_SPECTRUM_SHOW_CHANNEL_NAME
							//update channel names stored in memory
							BOARD_gMR_LoadChannels();
						#endif
					}
				#endif
			}
		}
	}
}

void SETTINGS_SaveBatteryCalibration(const uint16_t * batteryCalibration)
{
	uint16_t buf[4];
	EEPROM_WriteBuffer(0x1F40, batteryCalibration, false);
	EEPROM_ReadBuffer( 0x1F48, buf, sizeof(buf));
	buf[0] = batteryCalibration[4];
	buf[1] = batteryCalibration[5];
	EEPROM_WriteBuffer(0x1F48, buf, false);
}

void SETTINGS_SaveChannelName(uint8_t channel, const char * name)
{
	uint16_t offset = channel * 16;
	uint8_t  buf[16];
	memset(&buf, 0x00, sizeof(buf));
	memcpy(buf, name, MIN(strlen(name),10u));
	EEPROM_WriteBuffer(0x0F50 + offset, buf, true);
	EEPROM_WriteBuffer(0x0F58 + offset, buf + 8, true);
}

void SETTINGS_FetchChannelName(char *s, const int channel)
{
	int i;

	if (s == NULL)
		return;

	memset(s, 0, 11);  // 's' had better be large enough !

	if (channel < 0)
		return;

	if (!RADIO_CheckValidChannel(channel, false, 0))
		return;


	EEPROM_ReadBuffer(0x0F50 + (channel * 16), s + 0, 8);
	EEPROM_ReadBuffer(0x0F58 + (channel * 16), s + 8, 2);

	for (i = 0; i < 10; i++)
		if (s[i] < 32 || s[i] > 127)
			break;                // invalid char

	s[i--] = 0;                   // null term

	while (i >= 0 && s[i] == 32)  // trim trailing spaces
		s[i--] = 0;               // null term
}

void SETTINGS_UpdateChannel(uint8_t channel, const VFO_Info_t *pVFO, bool keep)
{
#ifdef ENABLE_NOAA
	if (!IS_NOAA_CHANNEL(channel))
#endif
	{
		uint8_t  state[8];
		ChannelAttributes_t  att = {
			.band = 0xf,
			.scanlist = 0,
			};        // default attributes

		uint16_t offset = 0x0D60 + (channel & ~7u);
		EEPROM_ReadBuffer(offset, state, sizeof(state));

		if (keep) {
			att.band = pVFO->Band;
			att.scanlist = pVFO->SCANLIST;
			if (state[channel & 7u] == att.__val)
				return; // no change in the attributes
		}

		state[channel & 7u] = att.__val;
		EEPROM_WriteBuffer(offset, state, true);

		gMR_ChannelAttributes[channel] = att;

		if (IS_MR_CHANNEL(channel)) {	// it's a memory channel
			if (!keep) {
				// clear/reset the channel name
				SETTINGS_SaveChannelName(channel, "");
			}
		}
	}
}

void SETTINGS_SetVfoFrequency(uint32_t frequency) {
	const uint8_t Vfo = gEeprom.TX_VFO;
	// clamp the frequency entered to some valid value
	if (frequency < RX_freq_min())
	{
		frequency = RX_freq_min();
	}
	else
	if (frequency >= BX4819_band1.upper && frequency < BX4819_band2.lower)
	{
		const uint32_t center = (BX4819_band1.upper + BX4819_band2.lower) / 2;
		frequency = (frequency < center) ? BX4819_band1.upper : BX4819_band2.lower;
	}
	else
	if (frequency > frequencyBandTable[ARRAY_SIZE(frequencyBandTable) - 1].upper)
	{
		frequency = frequencyBandTable[ARRAY_SIZE(frequencyBandTable) - 1].upper;
	}

	{
		const FREQUENCY_Band_t band = FREQUENCY_GetBand(frequency);

		#ifdef ENABLE_VOICE
			gAnotherVoiceID = (VOICE_ID_t)Key;
		#endif

		if (gTxVfo->Band != band)
		{
			gTxVfo->Band               = band;
			gEeprom.ScreenChannel[Vfo] = band + FREQ_CHANNEL_FIRST;
			gEeprom.FreqChannel[Vfo]   = band + FREQ_CHANNEL_FIRST;

			SETTINGS_SaveVfoIndices();

			RADIO_ConfigureChannel(Vfo, VFO_CONFIGURE_RELOAD);
		}

		// Autoset stepFrequency based on step setting
		gTxVfo->StepFrequency = gStepFrequencyTable[gTxVfo->STEP_SETTING];

		frequency = FREQUENCY_RoundToStep(frequency, gTxVfo->StepFrequency);

		if (frequency >= BX4819_band1.upper && frequency < BX4819_band2.lower)
		{	// clamp the frequency to the limit
			const uint32_t center = (BX4819_band1.upper + BX4819_band2.lower) / 2;
			frequency = (frequency < center) ? BX4819_band1.upper - gTxVfo->StepFrequency : BX4819_band2.lower;
		}

		gTxVfo->freq_config_RX.Frequency = frequency;
	}
}