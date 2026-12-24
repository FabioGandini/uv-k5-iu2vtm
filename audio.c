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

#ifdef ENABLE_FMRADIO
	#include "app/fm.h"
#endif
#include "audio.h"
#include "bsp/dp32g030/gpio.h"
#ifdef ENABLE_FMRADIO
	#include "driver/bk1080.h"
#endif
#include "driver/bk4819.h"
#include "driver/gpio.h"
#include "driver/system.h"
#include "driver/systick.h"
#include "functions.h"
#include "misc.h"
#include "settings.h"
#include "ui/ui.h"

#ifdef ENABLE_VOICE

	static const uint8_t VoiceClipLengthChinese[58] =
	{
		0x32, 0x32, 0x32, 0x37, 0x37, 0x32, 0x32, 0x32,
		0x32, 0x37, 0x37, 0x32, 0x64, 0x64, 0x64, 0x64,
		0x64, 0x69, 0x64, 0x69, 0x5A, 0x5F, 0x5F, 0x64,
		0x64, 0x69, 0x64, 0x64, 0x69, 0x69, 0x69, 0x64,
		0x64, 0x6E, 0x69, 0x5F, 0x64, 0x64, 0x64, 0x69,
		0x69, 0x69, 0x64, 0x69, 0x64, 0x64, 0x55, 0x5F,
		0x5A, 0x4B, 0x4B, 0x46, 0x46, 0x69, 0x64, 0x6E,
		0x5A, 0x64,
	};
	
	static const uint8_t VoiceClipLengthEnglish[76] =
	{
		0x50, 0x32, 0x2D, 0x2D, 0x2D, 0x37, 0x37, 0x37,
		0x32, 0x32, 0x3C, 0x37, 0x46, 0x46, 0x4B, 0x82,
		0x82, 0x6E, 0x82, 0x46, 0x96, 0x64, 0x46, 0x6E,
		0x78, 0x6E, 0x87, 0x64, 0x96, 0x96, 0x46, 0x9B,
		0x91, 0x82, 0x82, 0x73, 0x78, 0x64, 0x82, 0x6E,
		0x78, 0x82, 0x87, 0x6E, 0x55, 0x78, 0x64, 0x69,
		0x9B, 0x5A, 0x50, 0x3C, 0x32, 0x55, 0x64, 0x64,
		0x50, 0x46, 0x46, 0x46, 0x4B, 0x4B, 0x50, 0x50,
		0x55, 0x4B, 0x4B, 0x32, 0x32, 0x32, 0x32, 0x37,
		0x41, 0x32, 0x3C, 0x37,
	};
	
	VOICE_ID_t        gVoiceID[8];
	uint8_t           gVoiceReadIndex;
	uint8_t           gVoiceWriteIndex;
	volatile uint16_t gCountdownToPlayNextVoice_10ms;
	volatile bool     gFlagPlayQueuedVoice;
	VOICE_ID_t        gAnotherVoiceID = VOICE_ID_INVALID;
	
#endif


void AUDIO_PlayBeep(BEEP_Type_t Beep)
{
	// in the order of BEEP_Type_t. Unit of the frequency: 20 Hz, of the duration: 10 ms.
	// optional = can be disabled in the menu, extra = number of 60 ms beeps before the last one
	static const struct {
		uint8_t frequency;
		uint8_t duration : 6;
		uint8_t extra    : 2;
	} beeps[] = {
		{ 220 / 20, 50, 0},  // BEEP_NONE
		{1000 / 20,  6, 0},  // BEEP_1KHZ_60MS_OPTIONAL
		{ 500 / 20,  6, 1},  // BEEP_500HZ_60MS_DOUBLE_BEEP_OPTIONAL
		{ 440 / 20, 50, 0},  // BEEP_440HZ_500MS
		{ 880 / 20, 20, 0},  // BEEP_880HZ_200MS
		{ 880 / 20, 50, 0},  // BEEP_880HZ_500MS
		{ 500 / 20,  6, 1},  // BEEP_500HZ_60MS_DOUBLE_BEEP
		{ 440 / 20,  4, 0},  // BEEP_440HZ_40MS_OPTIONAL
		{ 880 / 20,  4, 0},  // BEEP_880HZ_40MS_OPTIONAL
		{ 880 / 20,  6, 2},  // BEEP_880HZ_60MS_TRIPLE_BEEP
	};

	if (!gEeprom.BEEP_CONTROL &&
	    (Beep <= BEEP_500HZ_60MS_DOUBLE_BEEP_OPTIONAL ||
	     Beep == BEEP_440HZ_40MS_OPTIONAL ||
	     Beep == BEEP_880HZ_40MS_OPTIONAL))
		return;

	if (gCurrentFunction == FUNCTION_RECEIVE || gCurrentFunction == FUNCTION_MONITOR)
		return;

	const uint16_t ToneConfig = BK4819_ReadRegister(BK4819_REG_71);

	AUDIO_AudioPathOff();

	if (gCurrentFunction == FUNCTION_POWER_SAVE && gRxIdleMode)
		BK4819_RX_TurnOn();

	#ifdef ENABLE_FMRADIO
		if (gFmRadioMode)
			BK1080_Mute(true);
	#endif

	SYSTEM_DelayMs(20);

	BK4819_PlayTone(beeps[Beep].frequency * 20, true);

	SYSTEM_DelayMs(2);

	AUDIO_AudioPathOn();

	SYSTEM_DelayMs(60);

	for (int i = beeps[Beep].extra; i >= 0; i--)
	{
		BK4819_ExitTxMute();
		SYSTEM_DelayMs(i ? 60 : beeps[Beep].duration * 10);
		BK4819_EnterTxMute();
		SYSTEM_DelayMs(20);
	}

	AUDIO_AudioPathOff();

	#ifdef ENABLE_VOX
		gVoxResumeCountdown = 80;    // the beep must not start the VOX
	#endif

	SYSTEM_DelayMs(5);
	BK4819_TurnsOffTones_TurnsOnRX();
	SYSTEM_DelayMs(5);
	BK4819_WriteRegister(BK4819_REG_71, ToneConfig);

	#ifdef ENABLE_MESSENGER
		// the tone generator also gives the bit rate to the modem: back as MSG_ConfigureFSK
		if (gEeprom.MESSENGER_CONFIG.data.receive)
			BK4819_WriteRegister(BK4819_REG_70, (1u << 7) | 96);
	#endif

	if (gEnableSpeaker)
		AUDIO_AudioPathOn();

	#ifdef ENABLE_FMRADIO
		if (gFmRadioMode)
			BK1080_Mute(false);
	#endif

	if (gCurrentFunction == FUNCTION_POWER_SAVE && gRxIdleMode)
		BK4819_Sleep();
}

#ifdef ENABLE_VOICE

	void AUDIO_PlayVoice(uint8_t VoiceID)
	{
		unsigned int i;
	
		GPIO_SetBit(&GPIOA->DATA, GPIOA_PIN_VOICE_0);
		SYSTEM_DelayMs(20);
		GPIO_ClearBit(&GPIOA->DATA, GPIOA_PIN_VOICE_0);
	
		for (i = 0; i < 8; i++)
		{
			if ((VoiceID & 0x80U) == 0)
				GPIO_ClearBit(&GPIOA->DATA, GPIOA_PIN_VOICE_1);
			else
				GPIO_SetBit(&GPIOA->DATA, GPIOA_PIN_VOICE_1);
	
			SYSTICK_DelayUs(1000);
			GPIO_SetBit(&GPIOA->DATA, GPIOA_PIN_VOICE_0);
			SYSTICK_DelayUs(1200);
			GPIO_ClearBit(&GPIOA->DATA, GPIOA_PIN_VOICE_0);
			VoiceID <<= 1;
			SYSTICK_DelayUs(200);
		}
	}
	
	void AUDIO_PlaySingleVoice(bool bFlag)
	{
		uint8_t VoiceID;
		uint8_t Delay;
	
		VoiceID = gVoiceID[0];
	
		if (gEeprom.VOICE_PROMPT != VOICE_PROMPT_OFF && gVoiceWriteIndex > 0)
		{
			if (gEeprom.VOICE_PROMPT == VOICE_PROMPT_CHINESE)
			{	// Chinese
				if (VoiceID >= ARRAY_SIZE(VoiceClipLengthChinese))
					goto Bailout;
	
				Delay    = VoiceClipLengthChinese[VoiceID];
				VoiceID += VOICE_ID_CHI_BASE;
			}
			else
			{	// English
				if (VoiceID >= ARRAY_SIZE(VoiceClipLengthEnglish))
					goto Bailout;
	
				Delay    = VoiceClipLengthEnglish[VoiceID];
				VoiceID += VOICE_ID_ENG_BASE;
			}
	
			if (gCurrentFunction == FUNCTION_RECEIVE ||
			    gCurrentFunction == FUNCTION_MONITOR ||
			    gCurrentFunction == FUNCTION_INCOMING)   // 1of11
				BK4819_SetAF(BK4819_AF_MUTE);
	
			#ifdef ENABLE_FMRADIO
				if (gFmRadioMode)
					BK1080_Mute(true);
			#endif
			
			AUDIO_AudioPathOn();

			#ifdef ENABLE_VOX
				gVoxResumeCountdown = 2000;
			#endif
			
			SYSTEM_DelayMs(5);
			AUDIO_PlayVoice(VoiceID);
	
			if (gVoiceWriteIndex == 1)
				Delay += 3;
	
			if (bFlag)
			{
				SYSTEM_DelayMs(Delay * 10);
	
				if (gCurrentFunction == FUNCTION_RECEIVE ||
				    gCurrentFunction == FUNCTION_MONITOR ||
					gCurrentFunction == FUNCTION_INCOMING)	// 1of11
					RADIO_SetModulation(gRxVfo->Modulation);
	
				#ifdef ENABLE_FMRADIO
					if (gFmRadioMode)
						BK1080_Mute(false);
				#endif
				
				if (!gEnableSpeaker)
					AUDIO_AudioPathOff();
	
				gVoiceWriteIndex    = 0;
				gVoiceReadIndex     = 0;
	
				#ifdef ENABLE_VOX
					gVoxResumeCountdown = 80;
				#endif
					
				return;
			}
	
			gVoiceReadIndex                = 1;
			gCountdownToPlayNextVoice_10ms = Delay;
			gFlagPlayQueuedVoice           = false;
	
			return;
		}
	
	Bailout:
		gVoiceReadIndex  = 0;
		gVoiceWriteIndex = 0;
	}
	
	void AUDIO_SetVoiceID(uint8_t Index, VOICE_ID_t VoiceID)
	{
		if (Index >= ARRAY_SIZE(gVoiceID))
			return;
	
		if (Index == 0)
		{
			gVoiceWriteIndex = 0;
			gVoiceReadIndex  = 0;
		}
	
		gVoiceID[Index] = VoiceID;
	
		gVoiceWriteIndex++;
	}
	
	uint8_t AUDIO_SetDigitVoice(uint8_t Index, uint16_t Value)
	{
		uint16_t Remainder;
		uint8_t  Result;
		uint8_t  Count;
	
		if (Index == 0)
		{
			gVoiceWriteIndex = 0;
			gVoiceReadIndex  = 0;
		}
	
		Count     = 0;
		Result    = Value / 1000U;
		Remainder = Value % 1000U;
		if (Remainder < 100U)
		{
			if (Remainder < 10U)
				goto Skip;
		}
		else
		{
			Result = Remainder / 100U;
			gVoiceID[gVoiceWriteIndex++] = (VOICE_ID_t)Result;
			Count++;
			Remainder -= Result * 100U;
		}
		Result = Remainder / 10U;
		gVoiceID[gVoiceWriteIndex++] = (VOICE_ID_t)Result;
		Count++;
		Remainder -= Result * 10U;
	
	Skip:
		gVoiceID[gVoiceWriteIndex++] = (VOICE_ID_t)Remainder;
	
		return Count + 1U;
	}
	
	void AUDIO_PlayQueuedVoice(void)
	{
		uint8_t VoiceID;
		uint8_t Delay;
		bool    Skip;
	
		Skip = false;
	
		if (gVoiceReadIndex != gVoiceWriteIndex && gEeprom.VOICE_PROMPT != VOICE_PROMPT_OFF)
		{
			VoiceID = gVoiceID[gVoiceReadIndex];
			if (gEeprom.VOICE_PROMPT == VOICE_PROMPT_CHINESE)
			{
				if (VoiceID < ARRAY_SIZE(VoiceClipLengthChinese))
				{
					Delay = VoiceClipLengthChinese[VoiceID];
					VoiceID += VOICE_ID_CHI_BASE;
				}
				else
					Skip = true;
			}
			else
			{
				if (VoiceID < ARRAY_SIZE(VoiceClipLengthEnglish))
				{
					Delay = VoiceClipLengthEnglish[VoiceID];
					VoiceID += VOICE_ID_ENG_BASE;
				}
				else
					Skip = true;
			}
	
			gVoiceReadIndex++;
	
			if (!Skip)
			{
				if (gVoiceReadIndex == gVoiceWriteIndex)
					Delay += 3;
	
				AUDIO_PlayVoice(VoiceID);
				
				gCountdownToPlayNextVoice_10ms = Delay;
				gFlagPlayQueuedVoice           = false;

				#ifdef ENABLE_VOX
					gVoxResumeCountdown = 2000;
				#endif
	
				return;
			}
		}
	
		if (gCurrentFunction == FUNCTION_RECEIVE ||
		    gCurrentFunction == FUNCTION_MONITOR ||
		    gCurrentFunction == FUNCTION_INCOMING)    // 1of11
			RADIO_SetModulation(gRxVfo->Modulation);
	
		#ifdef ENABLE_FMRADIO
			if (gFmRadioMode)
				BK1080_Mute(false);
		#endif
		
		if (!gEnableSpeaker)
			AUDIO_AudioPathOff();
	
		#ifdef ENABLE_VOX
			gVoxResumeCountdown = 80;
		#endif
		
		gVoiceWriteIndex    = 0;
		gVoiceReadIndex     = 0;
	}

#endif

