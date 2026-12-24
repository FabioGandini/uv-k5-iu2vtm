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

#ifndef UI_MENU_H
#define UI_MENU_H

#include <stdbool.h>
#include <stdint.h>

#include "settings.h"

enum
{
	MENU_SQL = 0,
	MENU_STEP,
	MENU_TXP,
	MENU_R_DCS,
	MENU_R_CTCS,
	MENU_T_DCS,
	MENU_T_CTCS,
	MENU_SFT_D,
	MENU_OFFSET,
	MENU_RX_OFFSET,
	MENU_TOT,
	MENU_W_N,
	MENU_SCR,
	MENU_BCL,
	MENU_MEM_CH,
	MENU_DEL_CH,
	MENU_MEM_NAME,
	MENU_MDF,
	MENU_SAVE,
	MENU_ABR,
	MENU_ABR_ON_TX_RX,
	MENU_ABR_MIN,
	MENU_ABR_MAX,
	MENU_TDR,
	MENU_ENC_KEY,
	MENU_MSG_ENC,
	MENU_MSG_RX,
	MENU_MSG_ACK,
	MENU_MSG_MODULATION,
	MENU_BEEP,
	MENU_SC_REV,
	MENU_AUTOLK,
	MENU_S_LIST,
	MENU_SQL_TONE,
	MENU_MIC,
	MENU_COMPAND,
	MENU_1_CALL,
	MENU_D_LIVE_DEC,
	MENU_PONMSG,
	MENU_ROGER,
	MENU_VOL,
	MENU_BAT_TXT,
	MENU_AM,
	MENU_RESET,
	MENU_F_LOCK,
	MENU_200TX,
	MENU_350TX,
	MENU_500TX,
	MENU_350EN,
	MENU_SCREN,
	MENU_BATCAL,  // battery voltage calibration
	MENU_F1SHRT,
	MENU_F1LONG,
	MENU_F2SHRT,
	MENU_F2LONG,
	MENU_MLONG,
	MENU_BATTYP,
	MENU_RX_AGC,
	MENU_END = 0xFF
};

// first of the items shown only with PTT + side key 1 at power on
#define FIRST_HIDDEN_MENU_ITEM MENU_F_LOCK

// where the value of a menu item is
enum {
	T_SPECIAL = 0,  // handled by id in app/menu.c
	T_EE,           // uint8_t in gEeprom
	T_VFO,          // uint8_t in gTxVfo
	T_BIT           // + n: bit n of gEeprom.MESSENGER_CONFIG
};

// what has to be done after the value has changed
enum {
	// save the settings, then ...
	A_SAVE = 0,
	A_RECONF,       // reconfigure the radio
	A_CONFIGURE,    // configure the VFO
	A_RELOAD,       // reload both VFO's
	// save the channel
	A_CHANNEL,
	A_ATTRIBUTES    // save only the channel attributes
};

// One line per menu item: to add a setting that is an uint8_t of gEeprom or
// of the VFO, a new line in MenuList[] is all that is needed.
typedef struct {
	char        name[7];   // menu display area only has room for 6 characters
	uint8_t     menu_id;
	const char *list;      // names of the values separated by \0, NULL = show the number
	uint8_t     max;       // highest value, 0 = no limits
	uint8_t     type;      // T_xxx
	uint8_t     var;       // offset of the value
	uint8_t     after;     // A_xxx
} t_menu_item;

extern const t_menu_item MenuList[];

#define BACKLIGHT_TIME_MAX    7   // always on
#define TX_TIMEOUT_MAX       10   // 15 min
#define SCRAMBLER_MAX        10

extern const uint8_t     gSideFunctionIds[];

extern bool              gIsInSubMenu;
extern uint8_t           gMenuCursor;
extern int32_t           gSubMenuSelection;
extern char              edit_original[17];
extern char              edit[17];
extern int               edit_index;

void UI_DisplayMenu(void);
const t_menu_item *UI_MENU_GetItem(void);
int UI_MENU_GetCurrentMenuId();
uint8_t UI_MENU_GetMenuIdx(uint8_t id);
bool UI_MENU_IsAllowedToEdit(int menu_id);

#endif
