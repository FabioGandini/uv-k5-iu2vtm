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

#include "driver/st7565.h"
#include "external/printf/printf.h"
#include "font.h"
#include "ui/helper.h"
#include "ui/inputbox.h"
#include "misc.h"

#ifndef ARRAY_SIZE
	#define ARRAY_SIZE(arr) (sizeof(arr)/sizeof((arr)[0]))
#endif

// entry number 'n' of a list of strings separated by \0
const char *STR_Pick(const char *list, unsigned int n)
{
	while (n--)
		while (*list++) {}
	return list;
}

void UI_GenerateChannelString(char *pString, const uint8_t Channel)
{
	unsigned int i;

	if (gInputBoxIndex == 0)
	{
		sprintf(pString, "CH-%02u", Channel + 1);
		return;
	}

	pString[0] = 'C';
	pString[1] = 'H';
	pString[2] = '-';
	for (i = 0; i < 2; i++)
		pString[i + 3] = (gInputBox[i] == 10) ? '-' : gInputBox[i] + '0';
}

void UI_GenerateChannelStringEx(char *pString, const bool bShowPrefix, const uint8_t ChannelNumber)
{
	if (gInputBoxIndex > 0)
	{
		unsigned int i;
		for (i = 0; i < 3; i++)
			pString[i] = (gInputBox[i] == 10) ? '-' : gInputBox[i] + '0';
		pString[3] = 0;
		return;
	}

	if (bShowPrefix)
		sprintf(pString, "CH-%03u", ChannelNumber + 1);
	else
	if (ChannelNumber == 0xFF)
		strcpy(pString, "NULL");
	else
		sprintf(pString, "%03u", ChannelNumber + 1);
}

void UI_PrintString(const char *pString, uint8_t Start, uint8_t End, uint8_t Line, uint8_t Width)
{
	size_t i;
	size_t Length = strlen(pString);

	if (End > Start)
		Start += (((End - Start) - (Length * Width)) + 1) / 2;

	for (i = 0; i < Length; i++)
	{
		const unsigned int ofs   = (unsigned int)Start + (i * Width);
		if (pString[i] > ' ' && pString[i] < 127)
		{
			const unsigned int index = pString[i] - ' ' - 1;
			memmove(gFrameBuffer[Line + 0] + ofs, &gFontBig[index][0], 7);
			memmove(gFrameBuffer[Line + 1] + ofs, &gFontBig[index][7], 7);
		}
	}
}

// 7x8 text, 'font' is gFontSmall or gFontSmallBold
static void PrintSmall(const char *p, uint8_t *pFb, const uint8_t (*font)[6])
{
	for (; *p; p++, pFb += 7)
	{
		const unsigned int index = (uint8_t)*p - ' ' - 1u;
		if (index < ARRAY_SIZE(gFontSmall))
			memcpy(pFb + 1, font[index], 6);
	}
}

static void PrintSmallLine(const char *pString, uint8_t Start, uint8_t End, uint8_t Line, const uint8_t (*font)[6])
{
	if (End > Start)
		Start += (((End - Start) - (strlen(pString) * 7)) + 1) / 2;

	PrintSmall(pString, gFrameBuffer[Line] + Start, font);
}

void UI_PrintStringSmall(const char *pString, uint8_t Start, uint8_t End, uint8_t Line)
{
	PrintSmallLine(pString, Start, End, Line, gFontSmall);
}

#ifdef ENABLE_SMALL_BOLD
	void UI_PrintStringSmallBold(const char *pString, uint8_t Start, uint8_t End, uint8_t Line)
	{
		PrintSmallLine(pString, Start, End, Line, gFontSmallBold);
	}
#endif

void UI_PrintStringSmallBuffer(const char *pString, uint8_t *buffer)
{
	PrintSmall(pString, buffer, gFontSmall);
}

void UI_DisplayFrequency(const char *string, uint8_t X, uint8_t Y, bool center)
{
	const unsigned int char_width  = 13;
	uint8_t           *pFb0        = gFrameBuffer[Y] + X;
	uint8_t           *pFb1        = pFb0 + 128;
	bool               bCanDisplay = false;

	uint8_t len = strlen(string);
	for(int i = 0; i < len; i++) {
		char c = string[i];
		if(c=='-') c = '9' + 1;
		if (bCanDisplay || c != ' ')
		{
			bCanDisplay = true;
			if(c>='0' && c<='9' + 1) {
				memcpy(pFb0 + 2, gFontBigDigits[c-'0'],                  char_width - 3);
				memcpy(pFb1 + 2, gFontBigDigits[c-'0'] + char_width - 3, char_width - 3);
			}
			else if(c=='.') {
				*pFb1 = 0x60; pFb0++; pFb1++;
				*pFb1 = 0x60; pFb0++; pFb1++;
				*pFb1 = 0x60; pFb0++; pFb1++;
				continue;
			}
			
		}
		else if (center) {
			pFb0 -= 6;
			pFb1 -= 6;
		}
		pFb0 += char_width;
		pFb1 += char_width;
	}
}

void UI_DisplayPopup(const char *string) 
{
	memset(gFrameBuffer, 0, sizeof(gFrameBuffer));
	UI_PrintString(string, 9, 118, 2, 8);
	UI_PrintStringSmall("Press EXIT", 9, 118, 6);
}

// GUI functions

static void PutPixelTo(uint8_t *line, uint8_t y, bool fill)
{
	const uint8_t mask = 1u << (y & 7u);
	line += (y >> 3) * 128;
	if (fill)
		*line |= mask;
	else
		*line &= ~mask;
}

void PutPixel(uint8_t x, uint8_t y, bool fill)
{
	PutPixelTo(gFrameBuffer[0] + x, y, fill);
}

void UI_DrawDottedLineH(uint8_t x1, uint8_t x2, uint8_t y, uint8_t dotSpacing)
{
	for (; x1 <= x2; x1 += dotSpacing)
		PutPixel(x1, y, true);
}

void DrawVLine(int sy, int ey, int nx, bool fill)
{
	for (int i = sy; i <= ey; i++)
		if (i < 56 && nx < 128)
			PutPixel(nx, i, fill);
}

void GUI_DisplaySmallest(const char *pString, uint8_t x, uint8_t y, bool statusbar, bool fill)
{
	uint8_t *line = (statusbar ? gStatusLine : gFrameBuffer[0]) + x;

	for (; *pString; pString++, line++)
	{
		unsigned int c = (uint8_t)*pString - 0x20u;
		if (c >= ARRAY_SIZE(gFont3x5))
			c = '?' - 0x20;   // not printable
		for (unsigned int i = 0; i < 3; i++, line++)
			for (unsigned int j = 0; j < 6; j++)
				if ((gFont3x5[c][i] >> j) & 1u)
					PutPixelTo(line, y + j, fill);
	}
}

// up to 24 pixels of a column at any height: added to the display or inverted
void UI_DrawColumn(unsigned int x, unsigned int y, uint32_t bits, bool invert)
{
	if (x >= LCD_WIDTH)
		return;
	bits <<= y & 7u;
	for (y >>= 3; bits != 0 && y < ARRAY_SIZE(gFrameBuffer); y++, bits >>= 8)
	{
		if (invert)
			gFrameBuffer[y][x] ^= (uint8_t)bits;
		else
			gFrameBuffer[y][x] |= (uint8_t)bits;
	}
}

// text in the font of the channel names, returns the x after it (x >= LCD_WIDTH: only measure).
// Digits all take the same width. Bold: the horizontal strokes too are 2 pixels thick
unsigned int UI_PrintName(const char *s, unsigned int x, unsigned int y, unsigned int gap, bool bold)
{
	for (; *s; s++)
	{
		const unsigned int index = (uint8_t)*s - '!';
		const bool         digit = *s >= '0' && *s <= '9';
		if (index >= 94)
		{
			x += 5;
			continue;
		}
		const uint16_t *p = gFontName;
		unsigned int    w = 0;
		for (unsigned int i = 0; i <= index; i++)
		{
			p += w;
			w  = (gFontNameWidth[i / 2] >> ((i & 1u) * 4)) & 15u;
		}
		const unsigned int cell = digit ? 6 : w;
		for (unsigned int i = 0; i < w; i++)
		{
			unsigned int v = p[i];
			if (bold)
			{
				if (*s == 'g' || *s == 'p' || *s == 'q' || *s == 'y')       // 1 pixel higher
					v |= (v & 0x0004u) << 1 | (v & 0x0500u) >> 1;
				else
				if (digit || (*s >= 'A' && *s <= 'Z') || (*s >= 'a' && *s <= 'z'))
					v |= (v & 0x0019u) << 1 | (v & 0x0220u) >> 1;
			}
			UI_DrawColumn(x + (cell - w) / 2 + i, y, v, false);
		}
		x += cell + gap;
	}
	return x;
}

// 5x7 text (digits, capitals, + - . k), returns the x after it (x >= LCD_WIDTH: only measure)
unsigned int UI_PrintLabel(const char *s, unsigned int x, unsigned int y, bool bold)
{
	for (; *s; s++)
	{
		unsigned int c = (uint8_t)*s;
		if (c == ' ')
		{
			x += 3;
			continue;
		}
		if (c == '.')
		{
			UI_DrawColumn(x,     y, 0x60, false);
			UI_DrawColumn(x + 1, y, 0x60, false);
			x += 3;
			continue;
		}
		c = (c >= 'A' && c <= 'Z') ? c - 'A' + 10 : (c == '+') ? 36 : (c == '-') ? 37 : (c == 'k') ? 38 : (c - '0') % 10;
		for (unsigned int i = 0; i < 5; i++, x++)
		{
			UI_DrawColumn(x, y, gFontLabel[c][i], false);
			if (bold)
				UI_DrawColumn(x + 1, y, gFontLabel[c][i], false);
		}
		x += 1 + bold;
	}
	return x;
}

// the same, ending at 'right'
void UI_PrintLabelRight(const char *s, unsigned int right, unsigned int y)
{
	UI_PrintLabel(s, right + 2 - (UI_PrintLabel(s, LCD_WIDTH, y, false) - LCD_WIDTH), y, false);
}
