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

void UI_DisplayMSG(void) {
	
	char String[PAYLOAD_LENGTH + 2];

	memset(gFrameBuffer, 0, sizeof(gFrameBuffer));

	UI_PrintStringSmall("Messenger", 1, 127, 0);
	UI_DrawDottedLineH(2, 26, 3, 2);
	UI_DrawDottedLineH(100, 126, 3, 2);

	// received / sent messages
	for (unsigned int i = 0; i < 4; ++i)
		GUI_DisplaySmallest(rxMessage[i], 2, 8 + i * 7, false, true);

	// keyboard type and message being written
	UI_DrawDottedLineH(14, 126, 40, 4);
	for (unsigned int i = 36; i <= 44; i++)
	{	// box
		PutPixel(2, i, true);
		PutPixel(10, i, true);
		PutPixel(i - 34, 36, true);
		PutPixel(i - 34, 44, true);
	}
	GUI_DisplaySmallest((keyboardType == NUMERIC) ? "2" : (keyboardType == UPPERCASE) ? "B" : "b", 5, 38, false, true);

	sprintf(String, "%s_", cMessage);
	GUI_DisplaySmallest(String, 5, 48, false, true);

	ST7565_BlitFullScreen();
}

#endif