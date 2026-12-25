/* Original work Copyright 2023 joaquimorg
 * https://github.com/joaquimorg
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

#ifdef ENABLE_MESSENGER

#include <string.h>

#include <string.h>
#include "app/messenger.h"
#include "driver/st7565.h"
#include "external/printf/printf.h"
#include "misc.h"
#include "settings.h"
#include "ui/messenger.h"
#include "ui/helper.h"
#include "ui/inputbox.h"
#include "ui/ui.h"

#define MSG_COLUMNS 18
#define MSG_ROWS    4

// display lines taken by a message
static uint8_t MSG_Rows(const char *msg) {
	return (msg[0] == 0) ? 0 : (strlen(msg) > MSG_COLUMNS) ? 2 : 1;
}

// same look as the K1
void UI_DisplayMSG(void) {
	char    line[MSG_COLUMNS + 2];
	int8_t  row, idx;
	uint8_t rows = 0;

	memset(gFrameBuffer, 0, sizeof(gFrameBuffer));

	UI_PrintStringSmall(gMsgEditCallsign ? "Set Callsign" : "Messenger", 1, 127, 0);
	UI_DrawDottedLineH(2, 26, 3, 2);
	UI_DrawDottedLineH(100, 126, 3, 2);

	// received / sent messages, from the bottom up. A message longer than the display
	// goes on in a second line. If they are not all visible, DOWN shows the older ones
	// (gMsgScroll = newest messages skipped) and after the oldest it is back to the newest.
	for (idx = 0; idx <= (int8_t)ARRAY_SIZE(rxMessage) - gMsgScroll; idx++)
		if (idx < (int8_t)ARRAY_SIZE(rxMessage))
			rows += MSG_Rows(rxMessage[idx]);
	if (rows <= MSG_ROWS)
		gMsgScroll = 0;

	row = MSG_ROWS;
	for (idx = ARRAY_SIZE(rxMessage) - 1 - gMsgScroll; idx >= 0; idx--)
		for (uint8_t part = MSG_Rows(rxMessage[idx]); part-- > 0 && row > 0; row--) {
			snprintf(line, MSG_COLUMNS + 1, part ? "  %s" : "%s", rxMessage[idx] + part * MSG_COLUMNS);
			UI_PrintStringSmall(line, 1, 0, row);
		}

	if (gMsgScroll > 0)
		GUI_DisplaySmallest("^", 123, 43, false, true);   // below the list: the lines may be full

	// keyboard type and message being written (its end, so the cursor stays in view)
	UI_DrawDottedLineH(0, 127, 40, 2);
	GUI_DisplaySmallest((keyboardType == NUMERIC) ? "2" : (keyboardType == UPPERCASE) ? "B" : "b", 3, 50, false, true);

	rows = strlen(cMessage);
	snprintf(line, sizeof(line), "%s_", cMessage + ((rows > 15) ? rows - 15 : 0));
	UI_PrintStringSmall(line, 12, 0, 6);

	ST7565_BlitFullScreen();
}

#endif
