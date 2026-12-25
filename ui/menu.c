/* Original work Copyright 2023 Dual Tachyon
 * https://github.com/DualTachyon
 *
 * Modified work Copyright 2024 kamilsss655
 * https://github.com/kamilsss655
 *
 * Table driven menu 2026 IU2VTM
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
#include <stdlib.h>  // abs()

#include "app/menu.h"
#include "board.h"
#include "dcs.h"
#include "driver/backlight.h"
#include "driver/bk4819.h"
#include "driver/st7565.h"
#include "external/printf/printf.h"
#include "frequencies.h"
#include "helper/battery.h"
#include "helper/crypto.h"
#include "misc.h"
#include "radio.h"
#include "settings.h"
#include "ui/helper.h"
#include "ui/inputbox.h"
#include "ui/menu.h"
#include "ui/ui.h"

#define EE(field)   T_EE,  offsetof(EEPROM_Config_t, field)
#define VFO(field)  T_VFO, offsetof(VFO_Info_t, field)
#define BIT(n)      T_BIT + (n), 0
#define SPECIAL     T_SPECIAL, 0

static const char L_OFF_ON[] = "OFF\0ON";
static const char L_RX_TX[]  = "OFF\0TX\0RX\0TX/RX";

// same order as gSideFunctionIds[]
static const char L_KEYS[] =
	"NONE\0FLASH\nLIGHT\0POWER\0MONITOR\0SCAN\0"
#ifdef ENABLE_VOX
	"VOX\0"
#endif
#ifdef ENABLE_ALARM
	"ALARM\0"
#endif
	"FM RADIO\0"
#ifdef ENABLE_TX1750
	"1750HZ\0"
#endif
	"LOCK\nKEYPAD\0SWITCH\nVFO\0"
	"VFO/MR\0SWITCH\nDEMODUL\0SWITCH\nBANDWID\0SPECTRUM";
const uint8_t gSideFunctionIds[] = {
	ACTION_OPT_NONE, ACTION_OPT_FLASHLIGHT, ACTION_OPT_POWER, ACTION_OPT_MONITOR, ACTION_OPT_SCAN,
#ifdef ENABLE_VOX
	ACTION_OPT_VOX,
#endif
#ifdef ENABLE_ALARM
	ACTION_OPT_ALARM,
#endif
	ACTION_OPT_FM,
#ifdef ENABLE_TX1750
	ACTION_OPT_1750,
#endif
	ACTION_OPT_KEYLOCK, ACTION_OPT_A_B, ACTION_OPT_VFO_MR,
	ACTION_OPT_SWITCH_DEMODUL, ACTION_OPT_BANDWIDTH, ACTION_OPT_SPECTRUM
};
#define KEYS_MAX (sizeof(gSideFunctionIds) - 1)

const t_menu_item MenuList[] =
{
	{"Step",   MENU_STEP,          NULL,      20,  SPECIAL, 0},
	{"Bandw",  MENU_W_N,           bwNames,   4,   VFO(CHANNEL_BANDWIDTH), A_CHANNEL},
	{"TxPwr",  MENU_TXP,           "LOW\0MID\0HIGH", 2, VFO(OUTPUT_POWER), A_CHANNEL},
	{"RxDCS",  MENU_R_DCS,         NULL,      208, SPECIAL, 0},
	{"RxCTCS", MENU_R_CTCS,        NULL,      ARRAY_SIZE(CTCSS_Options), SPECIAL, 0},
	{"TxDCS",  MENU_T_DCS,         NULL,      208, SPECIAL, 0},
	{"TxCTCS", MENU_T_CTCS,        NULL,      ARRAY_SIZE(CTCSS_Options), SPECIAL, 0},
	{"TxODir", MENU_SFT_D,         "OFF\0+\0-", 2, VFO(TX_OFFSET_FREQUENCY_DIRECTION), A_CHANNEL},
	{"TxOffs", MENU_OFFSET,        NULL,      0,   SPECIAL, 0},
	{"RxOffs", MENU_RX_OFFSET,     NULL,      0,   SPECIAL, 0},
	{"Scramb", MENU_SCR,           NULL,      SCRAMBLER_MAX, VFO(SCRAMBLING_TYPE), A_CHANNEL},
	{"BusyCL", MENU_BCL,           L_OFF_ON,  1,   VFO(BUSY_CHANNEL_LOCK), A_CHANNEL},
	{"Compnd", MENU_COMPAND,       L_RX_TX,   3,   VFO(Compander), A_ATTRIBUTES},
	{"Demodu", MENU_AM,            gModulationStr, MODULATION_UKNOWN - 1, VFO(Modulation), A_CHANNEL},
	{"RxAGC",  MENU_RX_AGC,        "OFF\0SLOW\0FAST", 2, EE(RX_AGC), A_RELOAD},
	{"ScList", MENU_S_LIST,        NULL,      15,  VFO(SCANLIST), A_ATTRIBUTES},
	{"ChSave", MENU_MEM_CH,        NULL,      MR_CHANNEL_LAST, SPECIAL, 0},
	{"ChDele", MENU_DEL_CH,        NULL,      MR_CHANNEL_LAST, SPECIAL, 0},
	{"ChName", MENU_MEM_NAME,      NULL,      MR_CHANNEL_LAST, SPECIAL, 0},
	{"ScnRev", MENU_SC_REV,        "TIMEOUT\0CARRIER\0STOP", 2, EE(SCAN_RESUME_MODE), A_SAVE},
	{"F1Shrt", MENU_F1SHRT,        L_KEYS,    KEYS_MAX, SPECIAL, 0},
	{"F1Long", MENU_F1LONG,        L_KEYS,    KEYS_MAX, SPECIAL, 0},
	{"F2Shrt", MENU_F2SHRT,        L_KEYS,    KEYS_MAX, SPECIAL, 0},
	{"F2Long", MENU_F2LONG,        L_KEYS,    KEYS_MAX, SPECIAL, 0},
	{"M Long", MENU_MLONG,         L_KEYS,    KEYS_MAX, SPECIAL, 0},
	{"KeyLck", MENU_AUTOLK,        "OFF\0AUTO", 1, EE(AUTO_KEYPAD_LOCK), A_SAVE},
	{"TxTOut", MENU_TOT,           "30 sec\0" "1 min\0" "2 min\0" "3 min\0" "4 min\0" "5 min\0"
	                               "6 min\0" "7 min\0" "8 min\0" "9 min\0" "15 min", TX_TIMEOUT_MAX, EE(TX_TIMEOUT_TIMER), A_SAVE},
	{"BatSav", MENU_SAVE,          "OFF\0" "50%\0" "67%\0" "75%\0" "80%", 4, EE(BATTERY_SAVE), A_SAVE},
	{"Mic",    MENU_MIC,           NULL,      4,   EE(MIC_SENSITIVITY), A_RECONF},
	{"ChDisp", MENU_MDF,           "FREQ\0CHANNEL\nNUMBER\0NAME\0NAME\n+\nFREQ", 3, EE(CHANNEL_DISPLAY_MODE), A_SAVE},
	{"POnMsg", MENU_PONMSG,        "FULL\0MESSAGE\0VOLTAGE\0NONE", 3, EE(POWER_ON_DISPLAY_MODE), A_SAVE},
	{"BatTxt", MENU_BAT_TXT,       "NONE\0VOLTAGE\0PERCENT", 2, EE(SET_battery_text), A_SAVE},
	{"BackLt", MENU_ABR,           "OFF\0" "5 sec\0" "10 sec\0" "20 sec\0" "1 min\0" "2 min\0" "4 min\0ON",
	                                          BACKLIGHT_TIME_MAX, EE(BACKLIGHT_TIME), A_SAVE},
	{"BLMin",  MENU_ABR_MIN,       NULL,      9,   EE(BACKLIGHT_MIN), A_SAVE},
	{"BLMax",  MENU_ABR_MAX,       NULL,      10,  EE(BACKLIGHT_MAX), A_SAVE},
	{"BltTRX", MENU_ABR_ON_TX_RX,  L_RX_TX,   3,   EE(SET_backlight_on_tx_rx), A_SAVE},
	{"Beep",   MENU_BEEP,          L_OFF_ON,  1,   EE(BEEP_CONTROL), A_SAVE},
	{"Roger",  MENU_ROGER,         "OFF\0ROGER\0MDC", 2, EE(ROGER), A_SAVE},
	{"SqTone", MENU_SQL_TONE,      NULL,      ARRAY_SIZE(CTCSS_Options) - 1, EE(SQL_TONE), A_RELOAD},
	{"1 Call", MENU_1_CALL,        NULL,      MR_CHANNEL_LAST, EE(CHAN_1_CALL), A_SAVE},
#ifdef ENABLE_ALARM
	{"AlarmT", MENU_AL_MOD,        "SITE\0TONE", 1, EE(ALARM_MODE), A_SAVE},
#endif
	{"D Live", MENU_D_LIVE_DEC,    L_OFF_ON,  1,   EE(SET_live_DTMF_decoder), A_RECONF},
#ifdef ENABLE_VOX
	{"VOXSen", MENU_VOX,           NULL,      10,  SPECIAL, A_RECONF},           // 0 = OFF
	{"VOXDel", MENU_VOX_DELAY,     NULL,      10,  EE(VOX_DELAY), A_RECONF},
#endif
	{"BatVol", MENU_VOL,           NULL,      0,   SPECIAL, 0},
	{"RxMode", MENU_TDR,           "MAIN\nONLY\0DUAL RX\nRESPOND\0CROSS\nBAND\0MAIN TX\nDUAL RX", 3, SPECIAL, 0},
#ifdef ENABLE_PWRON_PASSWORD
	{"Passwd", MENU_PASSWORD,      NULL,      0,   SPECIAL, 0},                  // power on password
#endif
	{"EncKey", MENU_ENC_KEY,       NULL,      0,   SPECIAL, 0},
	{"MsgEnc", MENU_MSG_ENC,       L_OFF_ON,  1,   BIT(2), A_SAVE},
	{"MsgRX",  MENU_MSG_RX,        L_OFF_ON,  1,   BIT(0), A_SAVE},
	{"MsgACK", MENU_MSG_ACK,       L_OFF_ON,  1,   BIT(1), A_SAVE},
	// AFSK 1.2K only, like the UV-K1/K10: the other modes do not interoperate with them
	{"MsgMod", MENU_MSG_MODULATION, "AFSK 1.2K", 0, SPECIAL, 0},
	{"Sql",    MENU_SQL,           NULL,      9,   EE(SQUELCH_LEVEL), A_CONFIGURE},

	// hidden menu items from here on
	// enabled if pressing both the PTT and upper side button at power-on
	{"F Lock", MENU_F_LOCK,        "DEFAULT+\n137-174\n400-470\0" "FCC HAM\n144-148\n420-450\0"
	                               "CE HAM\n144-146\n430-440\0" "GB HAM\n144-148\n430-440\0"
	                               "137-174\n400-430\0" "137-174\n400-438\0" "PMR446\0" "DISABLE\nALL",
	                                          F_LOCK_LEN - 1, EE(SET_F_LOCK), A_SAVE},
	{"Tx 200", MENU_200TX,         L_OFF_ON,  1,   EE(SET_200TX), A_SAVE},
	{"Tx 350", MENU_350TX,         L_OFF_ON,  1,   EE(SET_350TX), A_SAVE},
	{"Tx 500", MENU_500TX,         L_OFF_ON,  1,   EE(SET_500TX), A_SAVE},
	{"350 En", MENU_350EN,         L_OFF_ON,  1,   EE(SET_350EN), A_RELOAD},
	{"ScraEn", MENU_SCREN,         L_OFF_ON,  1,   EE(SET_ScrambleEnable), A_RECONF},
	{"BatCal", MENU_BATCAL,        NULL,      1,   SPECIAL, 0},  // see MENU_GetLimits()
	{"BatTyp", MENU_BATTYP,        "1600mAh\0" "2200mAh", 1, EE(BATTERY_TYPE), A_SAVE},
	{"Reset",  MENU_RESET,         "VFO\0ALL", 1,  SPECIAL, 0},

	{"",       MENU_END,           NULL,      0,   SPECIAL, 0}   // end of list - DO NOT delete or move this
};

#define MENU_LIST_WIDTH 6                           // max no. of characters on the menu list (left side)
#define MENU_ITEM_X1    ((8 * MENU_LIST_WIDTH) + 2)
#define MENU_ITEM_X2    (LCD_WIDTH - 1)


// edit box
char    edit_original[17]; // a copy of the text before editing so that we can easily test for changes/difference
char    edit[17];

const t_menu_item *UI_MENU_GetItem(void)
{
	return &MenuList[MIN(gMenuCursor, ARRAY_SIZE(MenuList) - 1)];
}

int UI_MENU_GetCurrentMenuId()
{
	return UI_MENU_GetItem()->menu_id;
}

uint8_t UI_MENU_GetMenuIdx(uint8_t id)
{
	for (unsigned int i = 0; i < ARRAY_SIZE(MenuList); i++)
		if (MenuList[i].menu_id == id)
			return i;
	return 0;
}

bool UI_MENU_IsAllowedToEdit(int menu_id)
{	// items that make sense only in channel mode
	return !(menu_id == MENU_S_LIST || menu_id == MENU_DEL_CH || menu_id == MENU_MEM_NAME || menu_id == MENU_1_CALL)
		|| IS_MR_CHANNEL(gTxVfo->CHANNEL_SAVE);
}

static void PrintValue(const char *pString, uint8_t Line)
{
	UI_PrintString(pString, MENU_ITEM_X1, MENU_ITEM_X2, Line, 8);
}

// the text being edited and the cursor
static void PrintEdit(uint8_t x)
{
	UI_PrintString(edit, x, 0, 2, 8);
	if (edit_index < 10)
		UI_PrintString("^", x + (8 * edit_index), 0, 4, 8);
}

// one or more lines separated by \n, centered
static void PrintLines(char *p)
{
	unsigned int lines = 1;
	for (char *q = p; *q; q++)
		if (*q == '\n')
			lines++;

	for (unsigned int y = 2 - (lines / 2); lines; lines--, y += 2)
	{
		char *q = p;
		while (*q && *q != '\n')
			q++;
		*q = 0;
		PrintValue(p, y);
		p = q + 1;
	}
}

static void DisplayValue(const t_menu_item *item)
{
	char               String[32];
	const uint8_t      id  = item->menu_id;
	const int32_t      sel = gSubMenuSelection;

	String[0] = 0;

	if (!UI_MENU_IsAllowedToEdit(id))
	{
		PrintValue("NOT", 0);
		PrintValue("ALLOWED", 2);
		return;
	}

	if (item->list)
		strcpy(String, STR_Pick(item->list, sel));
	else
	switch (id)
	{
		default:
			sprintf(String, "%d", sel);
			break;

		case MENU_MIC:
		{	// display the mic gain in actual dB rather than just an index number
			const uint8_t mic = gMicGain_dB2[sel];
			sprintf(String, "+%u.%udB", mic / 2, (mic % 2) * 5);
			break;
		}

		case MENU_STEP:
		{
			const uint16_t step = gStepFrequencyTable[FREQUENCY_GetStepIdxFromSortedIdx(sel)];
			sprintf(String, "%d.%02ukHz", step / 100, step % 100);
			break;
		}

		case MENU_R_DCS:
		case MENU_T_DCS:
			if (sel == 0)
				goto off;
			sprintf(String, "D%03o%c", DCS_Options[(sel < 105) ? sel - 1 : sel - 105], (sel < 105) ? 'N' : 'I');
			break;

		case MENU_R_CTCS:
		case MENU_T_CTCS:
		case MENU_SQL_TONE:
		{
			const int i = (id == MENU_SQL_TONE) ? sel : sel - 1;
			if (i < 0)
				goto off;
			sprintf(String, "%u.%uHz", CTCSS_Options[i] / 10, CTCSS_Options[i] % 10);
			break;
		}

		case MENU_VOX:
			if (sel == 0)
				goto off;
			sprintf(String, "%d", sel);
			break;

		case MENU_PASSWORD:
			if (gIsInSubMenu && gInputBoxIndex > 0)
				sprintf(String, "%.4s", INPUTBOX_GetAscii());
			else
			if ((uint32_t)sel >= 10000)
				goto off;
			else
				strcpy(String, "****");
			break;

		case MENU_SCR:
			if (sel > 0 && gSetting_ScrambleEnable)
				BK4819_EnableScramble(sel - 1);
			else
				BK4819_DisableScramble();
			if (sel == 0)
			{
off:
				strcpy(String, "OFF");
				break;
			}
			sprintf(String, "%u00Hz", 25 + sel);
			break;

		case MENU_ABR_MIN:
		case MENU_ABR_MAX:
			sprintf(String, "%d", sel);
			if (gIsInSubMenu)
				BACKLIGHT_SetBrightness(sel);
			break;

		case MENU_OFFSET:
		case MENU_RX_OFFSET:
			if (!gIsInSubMenu || gInputBoxIndex == 0)
				sprintf(String, "%3d.%05u\nMHz", sel / 100000, abs(sel) % 100000);
			else
			{
				const char *ascii = INPUTBOX_GetAscii();
				sprintf(String, "%.3s.%.3s  \nMHz", ascii, ascii + 3);
			}
			break;

		case MENU_MEM_CH:
		case MENU_1_CALL:
		case MENU_DEL_CH:
		case MENU_MEM_NAME:
		{
			const bool editing = (id == MENU_MEM_NAME) && gIsInSubMenu && edit_index >= 0;

			UI_GenerateChannelStringEx(String, true, sel);
			PrintValue(String, 0);

			if (editing)
				PrintEdit(MENU_ITEM_X1);
			else
			{
				SETTINGS_FetchChannelName(String, sel);
				PrintValue(String[0] ? String : "--", 2);
			}

			if (!gAskForConfirmation)
			{	// show the frequency so that the user knows the channels frequency
				const uint32_t frequency = BOARD_fetchChannelFrequency(sel);
				sprintf(String, "%u.%05u", frequency / 100000, frequency % 100000);
				PrintValue(String, editing ? 5 : 4);
			}
			return;
		}

		case MENU_ENC_KEY:
			if (!gIsInSubMenu)
				strcpy(String, "****");
			else
			if (edit_index != -1 || gAskForConfirmation)
			{
				PrintEdit(MENU_ITEM_X1 - 2);
				return;
			}
			else
			{
				UI_PrintStringSmall("hashed value", 20, 0, 5);
				CRYPTO_DisplayHash(gEeprom.ENC_KEY, String, sizeof(gEeprom.ENC_KEY));
				String[8] = 0;
				UI_PrintString(String, MENU_ITEM_X1 - 2, 0, 2, 8);
				return;
			}
			break;

		case MENU_VOL:
			sprintf(String, "%u.%02uV\n%u%%",
				gBatteryVoltageAverage / 100, gBatteryVoltageAverage % 100,
				BATTERY_VoltsToPercent(gBatteryVoltageAverage));
			break;

		case MENU_BATCAL:
		{
			const uint16_t vol = (uint32_t)gBatteryVoltageAverage * gBatteryCalibration[3] / sel;
			sprintf(String, "%u.%02uV\n%u", vol / 100, vol % 100, sel);
			break;
		}
	}

	PrintLines(String);
}

void UI_DisplayMenu(void)
{
	char               String[8];
	const t_menu_item *item = UI_MENU_GetItem();
	const uint8_t      id   = item->menu_id;

	memset(gFrameBuffer, 0, sizeof(gFrameBuffer));

	if (!gIsInSubMenu)
	{	// previous, current and next menu item
		const unsigned int cur  = gMenuCursor;
		const unsigned int last = gMenuListCount - 1;

		UI_PrintStringSmall(MenuList[(cur == 0) ? last : cur - 1].name, 0, 0, 1);
		UI_PrintString(item->name, 0, 0, 2, 8);
		UI_PrintStringSmall(MenuList[(cur >= last) ? 0 : cur + 1].name, 0, 0, 4);

		// draw the menu index number/count
		sprintf(String, "%2u.%u", 1 + cur, gMenuListCount);
		UI_PrintStringSmall(String, 2, 0, 6);
	}
	else
		UI_PrintString(item->name, 0, 0, 0, 8);

	DisplayValue(item);

	if ((id == MENU_R_CTCS || id == MENU_R_DCS) && gCssBackgroundScan)
		PrintValue("SCAN", 4);

	if ((id >= MENU_R_DCS && id <= MENU_T_CTCS) || id == MENU_SQL_TONE)
	{
		sprintf(String, "%2d", gSubMenuSelection);
		UI_PrintStringSmall(String, 105, 0, 0);
	}

	if (gAskForConfirmation && MENU_NeedsConfirmation(id))
		PrintValue((gAskForConfirmation == 1) ? "SURE?" : "WAIT!", 5);

	ST7565_BlitFullScreen();
}
