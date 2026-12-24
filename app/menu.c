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

#if !defined(ENABLE_OVERLAY)
	#include "ARMCM0.h"
#endif
#include "app/dtmf.h"
#include "app/generic.h"
#include "app/menu.h"
#include "app/scanner.h"
#include "audio.h"
#include "board.h"
#include "bsp/dp32g030/gpio.h"
#include "driver/backlight.h"
#include "driver/bk4819.h"
#include "driver/eeprom.h"
#include "driver/gpio.h"
#include "driver/keyboard.h"
#include "frequencies.h"
#include "helper/battery.h"
#include "misc.h"
#include "settings.h"
#if defined(ENABLE_OVERLAY)
	#include "sram-overlay.h"
#endif
#include "ui/inputbox.h"
#include "ui/menu.h"
#include "ui/menu.h"
#include "ui/ui.h"


void MENU_StartCssScan(void)
{
	SCANNER_Start(true);
	gUpdateStatus = true;
	gCssBackgroundScan = true;

	gRequestDisplayScreen = DISPLAY_MENU;
}

void MENU_CssScanFound(void)
{
	if(gScanCssResultType == CODE_TYPE_DIGITAL || gScanCssResultType == CODE_TYPE_REVERSE_DIGITAL) {
		gMenuCursor = UI_MENU_GetMenuIdx(MENU_R_DCS);
	}
	else if(gScanCssResultType == CODE_TYPE_CONTINUOUS_TONE) {
		gMenuCursor = UI_MENU_GetMenuIdx(MENU_R_CTCS);
	}

	MENU_ShowCurrentSetting();

	gUpdateStatus = true;
	gUpdateDisplay = true;
}

void MENU_StopCssScan(void)
{
	gCssBackgroundScan = false;
	
	gUpdateDisplay = true;
	gUpdateStatus = true;
}


bool MENU_NeedsConfirmation(uint8_t menu_id)
{
	return menu_id == MENU_RESET || menu_id == MENU_MEM_CH || menu_id == MENU_DEL_CH
		|| menu_id == MENU_MEM_NAME || menu_id == MENU_ENC_KEY;
}

// true while a channel name or the encryption key is being edited
static bool IsEditing(void)
{
	const int id = UI_MENU_GetCurrentMenuId();
	return edit_index >= 0 && (id == MENU_MEM_NAME || id == MENU_ENC_KEY);
}

static void EditPutChar(char c)
{
	if (edit_index >= 10)
		return;

	edit[edit_index] = c;

	if (++edit_index >= 10)
	{	// exit edit
		gFlagAcceptSetting  = false;
		gAskForConfirmation = 1;
	}

	gRequestDisplayScreen = DISPLAY_MENU;
}

// false if the item has no limits
static bool MENU_GetLimits(int32_t *pMin, int32_t *pMax)
{
	const t_menu_item *item = UI_MENU_GetItem();

	*pMin = (item->menu_id == MENU_ABR_MAX);
	*pMax = item->max;

	if (item->menu_id == MENU_BATCAL)
	{
		*pMin = 1600;
		*pMax = 2200;
	}

	return item->max != 0;
}

// the uint8_t in memory of an item of type T_EE or T_VFO
static uint8_t *ItemValue(const t_menu_item *item)
{
	return ((item->type == T_VFO) ? (uint8_t *)gTxVfo : (uint8_t *)&gEeprom) + item->var;
}

static uint8_t *KeyAction(uint8_t id)
{	// F1SHRT, F1LONG, F2SHRT, F2LONG, MLONG
	return &gEeprom.KEY_1_SHORT_PRESS_ACTION + (id - MENU_F1SHRT);
}

void MENU_AcceptSetting(void)
{
	const t_menu_item *item    = UI_MENU_GetItem();
	const uint8_t      id      = item->menu_id;
	FREQ_Config_t     *pConfig = &gTxVfo->freq_config_RX;
	int32_t            Min;
	int32_t            Max;

	if (MENU_GetLimits(&Min, &Max))
	{
		if (gSubMenuSelection < Min) gSubMenuSelection = Min;
		else
		if (gSubMenuSelection > Max) gSubMenuSelection = Max;
	}

	const int32_t sel = gSubMenuSelection;

	if (item->type >= T_BIT)
	{
		const uint8_t mask = 1u << (item->type - T_BIT);
		gEeprom.MESSENGER_CONFIG.__val = (gEeprom.MESSENGER_CONFIG.__val & ~mask) | (sel ? mask : 0);
	}
	else
	if (item->type != T_SPECIAL)
		*ItemValue(item) = sel;

	switch (id)
	{
		// extra work of the items of the table

		case MENU_AUTOLK:
			gKeyLockCountdown = 30;
			break;

		case MENU_ABR_MIN:
			gEeprom.BACKLIGHT_MAX = MAX(sel + 1, gEeprom.BACKLIGHT_MAX);
			break;

		case MENU_ABR_MAX:
			gEeprom.BACKLIGHT_MIN = MIN(sel - 1, gEeprom.BACKLIGHT_MIN);
			break;

		case MENU_MIC:
			BOARD_EEPROM_LoadCalibration();
			break;

		case MENU_D_LIVE_DEC:
			gDTMF_RX_live_timeout = 0;
			memset(gDTMF_RX_live, 0, sizeof(gDTMF_RX_live));
			if (!sel)
				BK4819_DisableDTMF();
			break;

		// special items

		case MENU_STEP:
			gTxVfo->STEP_SETTING = FREQUENCY_GetStepIdxFromSortedIdx(sel);
			if (IS_FREQ_CHANNEL(gTxVfo->CHANNEL_SAVE))
				gRequestSaveChannel = 1;
			return;

		case MENU_T_DCS:
			pConfig = &gTxVfo->freq_config_TX;
			[[fallthrough]];
		case MENU_R_DCS:
			if (sel == 0)
			{
				if (pConfig->CodeType == CODE_TYPE_DIGITAL || pConfig->CodeType == CODE_TYPE_REVERSE_DIGITAL)
				{
					pConfig->CodeType = CODE_TYPE_OFF;
					pConfig->Code     = 0;
				}
			}
			else
			{
				pConfig->CodeType = (sel < 105) ? CODE_TYPE_DIGITAL : CODE_TYPE_REVERSE_DIGITAL;
				pConfig->Code     = (sel < 105) ? sel - 1 : sel - 105;
			}
			gRequestSaveChannel = 1;
			return;

		case MENU_T_CTCS:
			pConfig = &gTxVfo->freq_config_TX;
			[[fallthrough]];
		case MENU_R_CTCS:
			if (sel == 0)
			{
				if (pConfig->CodeType == CODE_TYPE_CONTINUOUS_TONE)
				{
					pConfig->CodeType = CODE_TYPE_OFF;
					pConfig->Code     = 0;
					BK4819_ExitSubAu();
				}
			}
			else
			{
				pConfig->CodeType = CODE_TYPE_CONTINUOUS_TONE;
				pConfig->Code     = sel - 1;
				BK4819_SetCTCSSFrequency(CTCSS_Options[sel - 1]);
			}
			gRequestSaveChannel = 1;
			return;

		case MENU_OFFSET:
			gTxVfo->TX_OFFSET_FREQUENCY = sel;
			gRequestSaveChannel         = 1;
			return;

		case MENU_RX_OFFSET:
			gEeprom.RX_OFFSET    = MIN(sel, RX_OFFSET_MAX);
			gFlagReconfigureVfos = true;
			break;

		#ifdef ENABLE_VOX
			case MENU_VOX:
				gEeprom.VOX_SWITCH = (sel != 0);
				if (sel != 0)
					gEeprom.VOX_LEVEL = sel - 1;
				BOARD_EEPROM_LoadCalibration();  // VOX thresholds
				break;
		#endif

		#ifdef ENABLE_PWRON_PASSWORD
			case MENU_PASSWORD:
				gEeprom.POWER_ON_PASSWORD = ((uint32_t)sel < PASSWORD_OFF) ? (uint32_t)sel : PASSWORD_OFF;
				break;
		#endif

		case MENU_ENC_KEY:
			memcpy(gEeprom.ENC_KEY, edit, sizeof(gEeprom.ENC_KEY));
			memset(edit, 0, sizeof(edit));
			break;

		case MENU_MEM_CH:
			gTxVfo->CHANNEL_SAVE              = sel;
			gEeprom.MrChannel[gEeprom.TX_VFO] = sel;
			gRequestSaveChannel               = 2;
			gVfoConfigureMode                 = VFO_CONFIGURE_RELOAD;
			gFlagResetVfos                    = true;
			return;

		case MENU_MEM_NAME:
			// trailing trim
			for (int i = 9; i >= 0; i--)
			{
				if (edit[i] != ' ' && edit[i] != '_' && edit[i] != 0x00 && edit[i] != 0xff)
					break;
				edit[i] = ' ';
			}
			SETTINGS_SaveChannelName(sel, edit);
			return;

		case MENU_DEL_CH:
			SETTINGS_UpdateChannel(sel, NULL, false);
			gVfoConfigureMode = VFO_CONFIGURE_RELOAD;
			gFlagResetVfos    = true;
			return;

		case MENU_TDR:
			gEeprom.DUAL_WATCH       = (gEeprom.TX_VFO + 1) * (sel & 1);
			gEeprom.CROSS_BAND_RX_TX = (gEeprom.TX_VFO + 1) * ((sel & 2) > 0);
			gFlagReconfigureVfos     = true;
			break;

		case MENU_RESET:
			BOARD_FactoryReset(sel);
			return;

		case MENU_BATCAL:
			gBatteryCalibration[3] = sel;         // 7.6V,  ~29%, 3 bars above this value
			SETTINGS_SaveBatteryCalibration(gBatteryCalibration);
			return;

		case MENU_F1SHRT:
		case MENU_F1LONG:
		case MENU_F2SHRT:
		case MENU_F2LONG:
		case MENU_MLONG:
			*KeyAction(id) = gSideFunctionIds[sel];
			break;

		case MENU_VOL:
		case MENU_END:
			return;
	}

	switch (item->after)
	{
		case A_CHANNEL:
			gRequestSaveChannel = 1;
			return;

		case A_ATTRIBUTES:
			SETTINGS_UpdateChannel(gTxVfo->CHANNEL_SAVE, gTxVfo, true);
			gVfoConfigureMode = VFO_CONFIGURE;
			gFlagResetVfos    = true;
			return;

		case A_RECONF:
			gFlagReconfigureVfos = true;
			break;

		case A_RELOAD:
			gFlagResetVfos = true;
			[[fallthrough]];
		case A_CONFIGURE:
			gVfoConfigureMode = (item->after == A_RELOAD) ? VFO_CONFIGURE_RELOAD : VFO_CONFIGURE;
			break;
	}

	gUpdateStatus        = true;
	gRequestSaveSettings = true;
}

void MENU_ShowCurrentSetting(void)
{
	const t_menu_item *item = UI_MENU_GetItem();
	const uint8_t      id   = item->menu_id;
	int32_t            sel  = 0;

	if (item->type >= T_BIT)
		sel = (gEeprom.MESSENGER_CONFIG.__val >> (item->type - T_BIT)) & 1u;
	else
	if (item->type != T_SPECIAL)
		sel = *ItemValue(item);
	else
	switch (id)
	{
		case MENU_STEP:
			sel = FREQUENCY_GetSortedIdxFromStepIdx(gTxVfo->STEP_SETTING);
			break;

		case MENU_R_DCS:
		case MENU_R_CTCS:
		case MENU_T_DCS:
		case MENU_T_CTCS:
		{
			const bool           rx     = (id <= MENU_R_CTCS);
			const FREQ_Config_t *config = rx ? &gTxVfo->freq_config_RX : &gTxVfo->freq_config_TX;
			DCS_CodeType_t       type   = config->CodeType;
			uint8_t              code   = config->Code;

			if (rx && gScanUseCssResult)
			{
				gScanUseCssResult = false;
				type = gScanCssResultType;
				code = gScanCssResultCode;
			}

			const bool tone = (id == MENU_R_CTCS || id == MENU_T_CTCS);
			if (type != CODE_TYPE_OFF && tone == (type == CODE_TYPE_CONTINUOUS_TONE))
				sel = code + ((type == CODE_TYPE_REVERSE_DIGITAL) ? 105 : 1);
			break;
		}

		case MENU_OFFSET:
			sel = gTxVfo->TX_OFFSET_FREQUENCY;
			break;

		case MENU_RX_OFFSET:
			sel = gEeprom.RX_OFFSET;
			break;

		case MENU_MEM_CH:
		case MENU_MEM_NAME:
			sel = gEeprom.MrChannel[gEeprom.TX_VFO];
			break;

		case MENU_DEL_CH:
			sel = RADIO_FindNextChannel(gEeprom.MrChannel[gEeprom.TX_VFO], 1, false, 1);
			break;

		case MENU_TDR:
			sel = (gEeprom.DUAL_WATCH != DUAL_WATCH_OFF) + (gEeprom.CROSS_BAND_RX_TX != CROSS_BAND_OFF) * 2;
			break;

		#ifdef ENABLE_VOX
			case MENU_VOX:
				sel = gEeprom.VOX_SWITCH ? gEeprom.VOX_LEVEL + 1 : 0;
				break;
		#endif

		#ifdef ENABLE_PWRON_PASSWORD
			case MENU_PASSWORD:
				sel = gEeprom.POWER_ON_PASSWORD;
				break;
		#endif

		case MENU_BATCAL:
			sel = gBatteryCalibration[3];
			break;

		case MENU_F1SHRT:
		case MENU_F1LONG:
		case MENU_F2SHRT:
		case MENU_F2LONG:
		case MENU_MLONG:
			for (sel = item->max; sel > 0 && gSideFunctionIds[sel] != *KeyAction(id); sel--) {}
			break;
	}

	gSubMenuSelection = sel;
}

static void MENU_Key_0_to_9(KEY_Code_t Key)
{
	const int id = UI_MENU_GetCurrentMenuId();
	int32_t   Min;
	int32_t   Max;
	uint16_t  Value = 0;

	if (IsEditing())
	{
		EditPutChar('0' + Key - KEY_0);
		return;
	}

	INPUTBOX_Append(Key);

	gRequestDisplayScreen = DISPLAY_MENU;

	// the number entered up to now
	for (unsigned int i = 0; i < gInputBoxIndex && i < 3; i++)
		Value = Value * 10 + gInputBox[i];

	if (!gIsInSubMenu)
	{	// go to a menu item by number
		if (gInputBoxIndex == 2)
		{
			gInputBoxIndex = 0;
			if (Value > gMenuListCount)
			{	// too big: the last key is the first digit of another number
				gInputBox[0]   = gInputBox[1];
				gInputBoxIndex = 1;
				Value          = gInputBox[0];
			}
		}

		if (Value > 0 && Value <= gMenuListCount)
		{
			gMenuCursor         = Value - 1;
			gFlagRefreshSetting = true;
			return;
		}

		gInputBoxIndex = 0;
		goto error;
	}

	if (id == MENU_OFFSET || id == MENU_RX_OFFSET)
	{
		if (gInputBoxIndex < 6)
			return;  // invalid frequency

		const uint32_t Frequency = StrToUL(INPUTBOX_GetAscii()) * 100;
		gSubMenuSelection = (id == MENU_OFFSET) ? FREQUENCY_RoundToStep(Frequency, gTxVfo->StepFrequency) : Frequency;
		gInputBoxIndex    = 0;
		return;
	}

	#ifdef ENABLE_PWRON_PASSWORD
		if (id == MENU_PASSWORD)
		{	// 4 digits
			if (gInputBoxIndex < 4)
				return;

			gSubMenuSelection = StrToUL(INPUTBOX_GetAscii());
			gInputBoxIndex    = 0;
			return;
		}
	#endif

	if (id == MENU_MEM_CH || id == MENU_DEL_CH || id == MENU_1_CALL || id == MENU_MEM_NAME)
	{	// enter 3-digit channel number
		if (gInputBoxIndex < 3)
			return;

		gInputBoxIndex = 0;

		Value--;
		if (!IS_MR_CHANNEL(Value))
			goto error;

		gSubMenuSelection = Value;
		return;
	}

	if (!MENU_GetLimits(&Min, &Max))
	{
		gInputBoxIndex = 0;
		goto error;
	}

	if (gInputBoxIndex == ((Max >= 100) ? 3 : (Max >= 10) ? 2 : 1))
		gInputBoxIndex = 0;

	if (Value <= Max)
	{
		gSubMenuSelection = Value;
		return;
	}

error:
	gBeepToPlay = BEEP_500HZ_60MS_DOUBLE_BEEP_OPTIONAL;
}

static void MENU_Key_EXIT(void)
{
	if (gCssBackgroundScan)
	{
		MENU_StopCssScan();
		gRequestDisplayScreen = DISPLAY_MENU;
	}
	else
	if (gIsInSubMenu)
	{
		if (gInputBoxIndex == 0 || UI_MENU_GetCurrentMenuId() != MENU_OFFSET)
		{
			gAskForConfirmation = 0;
			gIsInSubMenu        = false;
			gInputBoxIndex      = 0;
			gFlagRefreshSetting = true;
		}
		else
			gInputBox[--gInputBoxIndex] = 10;

		gRequestDisplayScreen = DISPLAY_MENU;
		return;
	}
	else
	{
		gRequestDisplayScreen = DISPLAY_MAIN;

		if (gEeprom.BACKLIGHT_TIME == 0) // backlight set to always off
			BACKLIGHT_TurnOff();
	}

	gPttWasReleased = true;
}

static void MENU_Key_MENU(void)
{
	const int id = UI_MENU_GetCurrentMenuId();

	gRequestDisplayScreen = DISPLAY_MENU;

	if (!gIsInSubMenu)
	{
		if ((id == MENU_DEL_CH || id == MENU_MEM_NAME) && !RADIO_CheckValidChannel(gSubMenuSelection, false, 0))
			return;  // invalid channel

		gAskForConfirmation = 0;
		gIsInSubMenu        = true;
		gInputBoxIndex      = 0;
		edit_index          = -1;
		return;
	}

	if (id == MENU_ENC_KEY || id == MENU_MEM_NAME)
	{
		if (edit_index < 0)
		{	// enter edit mode
			if (id == MENU_MEM_NAME)
			{
				if (!RADIO_CheckValidChannel(gSubMenuSelection, false, 0))
					return;
				SETTINGS_FetchChannelName(edit, gSubMenuSelection);
			}

			// pad the text out with '_'
			edit_index = strlen(edit);
			while (edit_index < 10)
				edit[edit_index++] = '_';
			edit[edit_index] = 0;
			edit_index = 0;  // 'edit_index' is going to be used as the cursor position

			// make a copy so we can test for change when exiting the menu item
			if (id == MENU_MEM_NAME)
				memcpy(edit_original, edit, sizeof(edit_original));
			return;
		}

		if (edit_index < 10)
		{
			if (++edit_index < 10)
				return;	// next char

			if (id == MENU_MEM_NAME)
			{
				gFlagAcceptSetting  = false;
				gAskForConfirmation = 0;
				if (memcmp(edit_original, edit, sizeof(edit_original)) == 0)
					gIsInSubMenu = false;  // no change - drop it
			}
		}
	}

	// exiting the sub menu

	if (gIsInSubMenu)
	{
		if (MENU_NeedsConfirmation(id) && gAskForConfirmation == 0)
			gAskForConfirmation = 1;
		else
		{
			if (MENU_NeedsConfirmation(id))
			{
				gAskForConfirmation = 2;
				UI_DisplayMenu();

				if (id == MENU_RESET)
				{
					MENU_AcceptSetting();
					NVIC_SystemReset();
				}
				gAskForConfirmation = 0;
			}
			gFlagAcceptSetting = true;
			gIsInSubMenu       = false;
		}
	}

	SCANNER_Stop();

	gInputBoxIndex = 0;
}

static void MENU_Key_STAR(void)
{
	const int id = UI_MENU_GetCurrentMenuId();

	if (id == MENU_MEM_NAME && edit_index >= 0)
	{
		EditPutChar('-');
		return;
	}

	RADIO_SelectVfos();

	if (gRxVfo->Modulation != MODULATION_FM)
	{
		gBeepToPlay = BEEP_500HZ_60MS_DOUBLE_BEEP_OPTIONAL;
		return;
	}

	if ((id == MENU_R_CTCS || id == MENU_R_DCS) && gIsInSubMenu)
	{	// scan CTCSS or DCS to find the tone/code of the incoming signal
		if (!SCANNER_IsScanning())
			MENU_StartCssScan();
		else
			MENU_StopCssScan();
	}

	gPttWasReleased = true;
}

static void MENU_Key_UP_DOWN(bool bKeyHeld, int8_t Direction)
{
	const int id = UI_MENU_GetCurrentMenuId();

	if (gIsInSubMenu && IsEditing())
	{	// change the character
		if (edit_index < 10)
		{
			char c = edit[edit_index];
			do {
				c += Direction;
			} while (c >= 32 && c <= 126 && strchr("$%&!\"':;?^`|{}", c));
			edit[edit_index] = (c < 32) ? 126 : (c > 126) ? 32 : c;

			gRequestDisplayScreen = DISPLAY_MENU;
		}
		return;
	}

	if (!bKeyHeld)
	{
		gBeepToPlay    = BEEP_1KHZ_60MS_OPTIONAL;
		gInputBoxIndex = 0;
	}

	if (SCANNER_IsScanning())
		return;

	gRequestDisplayScreen = DISPLAY_MENU;

	if (!gIsInSubMenu)
	{
		gMenuCursor = NUMBER_AddWithWraparound(gMenuCursor, -Direction, 0, gMenuListCount - 1);

		gFlagRefreshSetting = true;

		if (UI_MENU_GetCurrentMenuId() != MENU_ABR && gEeprom.BACKLIGHT_TIME == 0) // backlight always off and not in the backlight menu
			BACKLIGHT_TurnOff();
	}
	else
	if (id == MENU_OFFSET || id == MENU_RX_OFFSET)
	{
		int32_t Offset = (Direction * gTxVfo->StepFrequency) + gSubMenuSelection;
		if (Offset >= 99999990)
			Offset = 0;
		else
		if (Offset < 0)
			Offset = 99999990;

		gSubMenuSelection = FREQUENCY_RoundToStep(Offset, gTxVfo->StepFrequency);
	}
	else
	#ifdef ENABLE_PWRON_PASSWORD
	if (id == MENU_PASSWORD)
		gSubMenuSelection = PASSWORD_OFF;
	else
	#endif
	if (id == MENU_DEL_CH || id == MENU_1_CALL || id == MENU_MEM_NAME)
	{
		const uint8_t Channel = RADIO_FindNextChannel(gSubMenuSelection + Direction, Direction, false, 0);
		if (Channel != 0xFF)
			gSubMenuSelection = Channel;
	}
	else
	{
		int32_t Min;
		int32_t Max;
		if (MENU_GetLimits(&Min, &Max))
			gSubMenuSelection = NUMBER_AddWithWraparound(MIN(MAX(gSubMenuSelection, Min), Max), Direction, Min, Max);
	}
}

void MENU_ProcessKeys(KEY_Code_t Key, bool bKeyPressed, bool bKeyHeld)
{
	if (Key == KEY_PTT)
		GENERIC_Key_PTT(bKeyPressed);
	else
	if (Key == KEY_F && !IsEditing())
		GENERIC_Key_F(bKeyPressed, bKeyHeld);
	else
	if (Key == KEY_MENU && !UI_MENU_IsAllowedToEdit(UI_MENU_GetCurrentMenuId()))
		gBeepToPlay = BEEP_500HZ_60MS_DOUBLE_BEEP_OPTIONAL;
	else
	if (bKeyPressed && (Key == KEY_UP || Key == KEY_DOWN))
		MENU_Key_UP_DOWN(bKeyHeld, (Key == KEY_UP) ? 1 : -1);
	else
	if (bKeyPressed && !bKeyHeld)
	{
		gBeepToPlay = BEEP_1KHZ_60MS_OPTIONAL;

		if (Key <= KEY_9)
			MENU_Key_0_to_9(Key);
		else
		if (Key == KEY_MENU)
			MENU_Key_MENU();
		else
		if (Key == KEY_EXIT)
			MENU_Key_EXIT();
		else
		if (Key == KEY_STAR)
			MENU_Key_STAR();
		else
		if (Key == KEY_F)
			EditPutChar(' ');
		else
			gBeepToPlay = BEEP_500HZ_60MS_DOUBLE_BEEP_OPTIONAL;
	}

	if (gScreenToDisplay == DISPLAY_MENU)
	{
		const int id = UI_MENU_GetCurrentMenuId();
		gMenuCountdown = (id == MENU_VOL || id == MENU_BATCAL) ? menu_timeout_long_500ms : menu_timeout_500ms;
	}
}
