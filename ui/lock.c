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

#ifdef ENABLE_PWRON_PASSWORD

#include <string.h>

#include "audio.h"
#include "driver/keyboard.h"
#include "driver/st7565.h"
#include "driver/system.h"
#include "misc.h"
#include "settings.h"
#include "ui/helper.h"
#include "ui/inputbox.h"
#include "ui/lock.h"

static void Render(void)
{
	char String[5];

	memset(gStatusLine,  0, sizeof(gStatusLine));
	memset(gFrameBuffer, 0, sizeof(gFrameBuffer));

	UI_PrintString("LOCK", 0, 127, 1, 10);
	for (unsigned int i = 0; i < 4; i++)
		String[i] = (gInputBox[i] == 10) ? '-' : '*';
	String[4] = 0;
	UI_PrintString(String, 0, 127, 3, 12);

	ST7565_BlitStatusLine();
	ST7565_BlitFullScreen();
}

// Wait for the right password. The original version erased the whole memory of
// the radio after 3 wrong attempts: this one only waits 5 seconds after each.
void UI_DisplayLock(void)
{
	KEY_Code_t   Last  = KEY_INVALID;
	unsigned int Count = 0;

	gInputBoxIndex = 0;
	memset(gInputBox, 10, sizeof(gInputBox));
	Render();

	while (1)
	{
		SYSTEM_DelayMs(10);

		const KEY_Code_t Key = KEYBOARD_Poll();

		if (Key != Last)
		{
			Last  = Key;
			Count = 0;
			continue;
		}

		if (++Count != key_debounce_10ms || Key == KEY_INVALID)
			continue;

		if (Key <= KEY_9)
			INPUTBOX_Append(Key);
		else
		if (Key == KEY_EXIT && gInputBoxIndex > 0)
			gInputBox[--gInputBoxIndex] = 10;

		Render();
		AUDIO_PlayBeep(BEEP_1KHZ_60MS_OPTIONAL);

		if (gInputBoxIndex == 4)
		{
			const uint32_t Password = StrToUL(INPUTBOX_GetAscii());

			gInputBoxIndex = 0;
			memset(gInputBox, 10, sizeof(gInputBox));

			if (Password == gEeprom.POWER_ON_PASSWORD)
				return;

			AUDIO_PlayBeep(BEEP_500HZ_60MS_DOUBLE_BEEP);
			SYSTEM_DelayMs(5000);
			Render();
		}
	}
}

#endif
