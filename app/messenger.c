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
#include "driver/keyboard.h"
#include "driver/st7565.h"
#include "driver/bk4819.h"
#include "external/printf/printf.h"
#include "misc.h"
#include "settings.h"
#include "radio.h"
#include "app.h"
#include "audio.h"
#include "functions.h"
#include "frequencies.h"
#include "driver/eeprom.h"
#include "driver/system.h"
#include "app/messenger.h"
#include "ui/ui.h"
#ifdef ENABLE_ENCRYPTION
	#include "helper/crypto.h"
#endif
#ifdef ENABLE_MESSENGER_UART
    #include "driver/uart.h"
#endif

const uint8_t MSG_BUTTON_STATE_HELD = 1 << 1;

const uint8_t MSG_BUTTON_EVENT_SHORT =  0;
const uint8_t MSG_BUTTON_EVENT_LONG =  MSG_BUTTON_STATE_HELD;

const uint8_t MAX_MSG_LENGTH = PAYLOAD_LENGTH - 1;

#define NEXT_CHAR_DELAY 100 // 10ms tick

char cMessage[PAYLOAD_LENGTH];
char lastcMessage[PAYLOAD_LENGTH];
char rxMessage[MSG_LINES][PAYLOAD_LENGTH + 2];
uint8_t gMsgScroll;     // newest messages skipped on the display
bool    gMsgEditCallsign;   // the T9 line is writing the callsign, not a message
unsigned char cIndex = 0;
unsigned char prevKey = 0, prevLetter = 0;


union DataPacket dataPacket;

uint16_t gErrorsDuringMSG;



// RSSI (dBm) of the last received packet, used for the PONG distance estimate
static int16_t gMsgLastRxRssiDbm;

// time since the last sync, to leave a reception that never ends
static uint8_t  gMsgRxTimeout_10ms;

// frequency of the packet we have to answer: no reply if the radio has moved meanwhile
static uint32_t gMsgReplyFrequency;

// a PING heard again within 3 s is the same one: answer once
static uint16_t gMsgPingDedup_10ms;

// callsign without a number: the PONG goes out twice, in case two radios answer together
static bool     gMsgPongRepeat;

static bool MSG_IsCallChar(const char c) {
	return c >= 0x20 && c <= 0x7E;      // the end is 0 or 0xFF (erased)
}

// "CALLSIGN:" put before the messages, empty if there is no callsign. Returns the length
static uint8_t MSG_BuildCallPrefix(char *dst) {
	uint8_t n = 0;
	while (n < sizeof(gEeprom.CALLSIGN) && MSG_IsCallChar(gEeprom.CALLSIGN[n])) {
		dst[n] = gEeprom.CALLSIGN[n];
		n++;
	}
	if (n > 0)
		dst[n++] = ':';
	dst[n] = 0;
	return n;
}

// characters that can be written: callsign and text have to fit in the packet
static uint8_t MSG_InputMax(void) {
	char prefix[sizeof(gEeprom.CALLSIGN) + 2];
	return gMsgEditCallsign ? (uint8_t)sizeof(gEeprom.CALLSIGN) : (uint8_t)(MAX_MSG_LENGTH - MSG_BuildCallPrefix(prefix));
}

static void MSG_ClearInput(void) {
	memset(cMessage, 0, sizeof(cMessage));
	cIndex     = 0;
	prevKey    = 0;
	prevLetter = 0;
}

// callsign editor (hold DOWN), same as the K1
static void MSG_EnterCallsignEdit(void) {
	MSG_ClearInput();
	cIndex = MSG_BuildCallPrefix(cMessage);
	if (cIndex > 0)
		cMessage[--cIndex] = 0;     // without the ':'
	gMsgEditCallsign = true;
}

static void MSG_ExitCallsignEdit(const bool save) {
	if (save) {
		memcpy(gEeprom.CALLSIGN, cMessage, sizeof(gEeprom.CALLSIGN));
		EEPROM_WriteBuffer(0x1D08, gEeprom.CALLSIGN, true);
	}
	gMsgEditCallsign = false;
	MSG_ClearInput();
}

// -----------------------------------------------------

void MSG_FSKSendData() {

	// turn off CTCSS/CDCSS during FFSK
	const uint16_t css_val = BK4819_ReadRegister(BK4819_REG_51);
	BK4819_WriteRegister(BK4819_REG_51, 0);

	// set the FM deviation level
	const uint16_t dev_val = BK4819_ReadRegister(BK4819_REG_40);

	{
		uint16_t deviation;
		switch (gEeprom.VfoInfo[gEeprom.TX_VFO].CHANNEL_BANDWIDTH)
		{
			case BK4819_FILTER_BW_WIDE:            deviation =  1300; break; // 20k // measurements by kamilsss655
			case BK4819_FILTER_BW_NARROW:          deviation =  1200; break; // 10k
			// case BK4819_FILTER_BW_NARROWAVIATION:  deviation =  850; break;  // 5k
			// case BK4819_FILTER_BW_NARROWER:        deviation =  850; break;  // 5k
			// case BK4819_FILTER_BW_NARROWEST:	      deviation =  850; break;  // 5k
			default:                               deviation =  850;  break;  // 5k
		}

		//BK4819_WriteRegister(0x40, (3u << 12) | (deviation & 0xfff));
		BK4819_WriteRegister(BK4819_REG_40, (dev_val & 0xf000) | (deviation & 0xfff));
	}

	// REG_2B   0
	//
	// <15> 1 Enable CTCSS/CDCSS DC cancellation after FM Demodulation   1 = enable 0 = disable
	// <14> 1 Enable AF DC cancellation after FM Demodulation            1 = enable 0 = disable
	// <10> 0 AF RX HPF 300Hz filter     0 = enable 1 = disable
	// <9>  0 AF RX LPF 3kHz filter      0 = enable 1 = disable
	// <8>  0 AF RX de-emphasis filter   0 = enable 1 = disable
	// <2>  0 AF TX HPF 300Hz filter     0 = enable 1 = disable
	// <1>  0 AF TX LPF filter           0 = enable 1 = disable
	// <0>  0 AF TX pre-emphasis filter  0 = enable 1 = disable
	//
	// disable the 300Hz HPF and FM pre-emphasis filter
	//
	const uint16_t filt_val = BK4819_ReadRegister(BK4819_REG_2B);
	BK4819_WriteRegister(BK4819_REG_2B, (1u << 2) | (1u << 0));
	
	MSG_ConfigureFSK(false);



	// carrier before the data. A radio in battery save listens 100 ms and sleeps
	// up to 400: messages and pings keep the carrier on longer than the sleep, or
	// they are lost half of the times. The sender of the message waits for the
	// ACK/PONG awake, so those stay short.
	SYSTEM_DelayMs((dataPacket.data.header == ACK_PACKET || dataPacket.data.header == PONG_PACKET) ? 100 : 500);

	{	// load the entire packet data into the TX FIFO buffer
		for (size_t i = 0; i < sizeof(dataPacket.serializedArray); i += 2) {
        	BK4819_WriteRegister(BK4819_REG_5F, (dataPacket.serializedArray[i + 1] << 8) | dataPacket.serializedArray[i]);
    	}
	}

	// enable FSK TX
	BK4819_FskEnableTx();

	{
		// allow up to 310ms for the TX to complete
		// if it takes any longer then somethings gone wrong, we shut the TX down
		unsigned int timeout = 1000 / 5;

		while (timeout-- > 0)
		{
			SYSTEM_DelayMs(5);
			if (BK4819_ReadRegister(BK4819_REG_0C) & (1u << 0))
			{	// we have interrupt flags
				BK4819_WriteRegister(BK4819_REG_02, 0);
				if (BK4819_ReadRegister(BK4819_REG_02) & BK4819_REG_02_FSK_TX_FINISHED)
					timeout = 0;       // TX is complete
			}
		}
	}
	//BK4819_WriteRegister(BK4819_REG_02, 0);

	SYSTEM_DelayMs(100);

	// disable TX
	MSG_ConfigureFSK(true);

	// restore FM deviation level
	BK4819_WriteRegister(BK4819_REG_40, dev_val);

	// restore TX/RX filtering
	BK4819_WriteRegister(BK4819_REG_2B, filt_val);

	// restore the CTCSS/CDCSS setting
	BK4819_WriteRegister(BK4819_REG_51, css_val);

}

void MSG_EnableRX(const bool enable) {

	if (enable) {
		MSG_ConfigureFSK(true);

		if(gEeprom.MESSENGER_CONFIG.data.receive)
			BK4819_FskEnableRx();
	} else {
		BK4819_WriteRegister(BK4819_REG_70, 0);
		BK4819_WriteRegister(BK4819_REG_58, 0);
	}
}


// -----------------------------------------------------

// scroll the message list and clear the last line
static void moveUP(void) {
	gMsgScroll = 0;
	memmove(rxMessage[0], rxMessage[1], sizeof(rxMessage) - sizeof(rxMessage[0]));
	memset(rxMessage[MSG_LINES - 1], 0, sizeof(rxMessage[MSG_LINES - 1]));
}

void MSG_SendPacket() {

	if ( msgStatus != READY ) return;

	RADIO_PrepareTX();

	if(RADIO_GetVfoState() != VFO_STATE_NORMAL){
		gRequestDisplayScreen = DISPLAY_MAIN;
		return;
	} 

	if ( strlen((char *)dataPacket.data.payload) > 0) {

		msgStatus = SENDING;

		RADIO_SetVfoState(VFO_STATE_NORMAL);
		BK4819_ToggleGpioOut(BK4819_GPIO6_PIN2_GREEN, false);
		BK4819_ToggleGpioOut(BK4819_GPIO5_PIN1_RED, true);

		// display sent message (before encryption)
		if (dataPacket.data.header < ACK_PACKET) {
			moveUP();
			sprintf(rxMessage[MSG_LINES - 1], "> %s", dataPacket.data.payload);
			memcpy(lastcMessage, cMessage, PAYLOAD_LENGTH);
			MSG_ClearInput();
		}

		#ifdef ENABLE_ENCRYPTION
			if(dataPacket.data.header == ENCRYPTED_MESSAGE_PACKET){

				CRYPTO_Random(dataPacket.data.nonce, NONCE_LENGTH);

				CRYPTO_Crypt(
					dataPacket.data.payload,
					PAYLOAD_LENGTH,
					dataPacket.data.payload,
					&dataPacket.data.nonce,
					gEncryptionKey);
			}
		#endif

		BK4819_DisableDTMF();

		// mute the mic during TX
		gMuteMic = true;

		SYSTEM_DelayMs(50);

		MSG_FSKSendData();

		SYSTEM_DelayMs(50);

		APP_EndTransmission(false);
		// this must be run after end of TX, otherwise radio will still TX transmit without even RED LED on
		FUNCTION_Select(FUNCTION_FOREGROUND);

		RADIO_SetVfoState(VFO_STATE_NORMAL);

		// disable mic mute after TX
		gMuteMic = false;

		BK4819_ToggleGpioOut(BK4819_GPIO5_PIN1_RED, false);

		MSG_EnableRX(true);

		// clear packet buffer
		MSG_ClearPacketBuffer();

		msgStatus = READY;

	} else {
		AUDIO_PlayBeep(BEEP_500HZ_60MS_DOUBLE_BEEP_OPTIONAL);
	}
}

void MSG_StorePacket(const uint16_t interrupt_bits) {

	//const uint16_t rx_sync_flags   = BK4819_ReadRegister(BK4819_REG_0B);

	const bool rx_sync             = (interrupt_bits & BK4819_REG_02_FSK_RX_SYNC) ? true : false;
	const bool rx_fifo_almost_full = (interrupt_bits & BK4819_REG_02_FSK_FIFO_ALMOST_FULL) ? true : false;
	const bool rx_finished         = (interrupt_bits & BK4819_REG_02_FSK_RX_FINISHED) ? true : false;

	//UART_printf("\nMSG : S%i, F%i, E%i | %i", rx_sync, rx_fifo_almost_full, rx_finished, interrupt_bits);

	if (rx_sync) {
		#ifdef ENABLE_MESSENGER_FSK_MUTE
			// prevent listening to fsk data and squelch (kamilsss655)
			// CTCSS codes seem to false trigger the rx_sync
			if(gCurrentCodeType == CODE_TYPE_OFF)
				AUDIO_AudioPathOff();
		#endif
		gFSKWriteIndex = 0;
		MSG_ClearPacketBuffer();
		msgStatus = RECEIVING;
		gMsgRxTimeout_10ms = 0;
	}

	if (rx_fifo_almost_full && msgStatus == RECEIVING) {

		const uint16_t count = BK4819_ReadRegister(BK4819_REG_5E) & (7u << 0);  // almost full threshold
		for (uint16_t i = 0; i < count; i++) {
			const uint16_t word = BK4819_ReadRegister(BK4819_REG_5F);
			if (gFSKWriteIndex < sizeof(dataPacket.serializedArray))
				dataPacket.serializedArray[gFSKWriteIndex++] = (word >> 0) & 0xff;
			if (gFSKWriteIndex < sizeof(dataPacket.serializedArray))
				dataPacket.serializedArray[gFSKWriteIndex++] = (word >> 8) & 0xff;
		}

		SYSTEM_DelayMs(10);

	}

	if (rx_finished) {
		gMsgLastRxRssiDbm = (int16_t)(BK4819_GetRSSI() / 2) - 160;
		// turn off green LED
		BK4819_ToggleGpioOut(BK4819_GPIO6_PIN2_GREEN, 0);
		BK4819_FskClearFifo();
		BK4819_FskEnableRx();
		msgStatus = READY;

		if (gFSKWriteIndex > 2) {
			MSG_HandleReceive();
		}
		gFSKWriteIndex = 0;
	}
}

// pseudo-random reply delay. The callsign makes it different in each radio
static uint16_t MSG_Jitter(uint16_t range) {
	static uint16_t r = 0xACE1;
	for (uint8_t i = 0; i < sizeof(gEeprom.CALLSIGN); i++)
		r = (r * 31u) + (uint8_t)gEeprom.CALLSIGN[i];
	r ^= BK4819_GetRSSI() ^ gFlashLightBlinkCounter;
	r ^= r << 7; r ^= r >> 9; r ^= r << 8;
	return r % range;
}

// a reply (ACK or PONG) is due when its countdown, that runs in the SysTick, gets
// to 1 (0 = nothing to send): wait more if the channel is busy
static bool MSG_ReplyDue(volatile uint16_t *countdown) {
	if (*countdown != 1)
		return false;
	*countdown = 0;
	if (gRxVfo->pRX->Frequency != gMsgReplyFrequency)
		return false;       // no longer on the channel of the message
	if (msgStatus != READY || g_SquelchLost || gCurrentFunction == FUNCTION_TRANSMIT ||
	    gCurrentFunction == FUNCTION_RECEIVE || gCurrentFunction == FUNCTION_INCOMING) {
		*countdown = 30 + MSG_Jitter(120);
		return false;
	}
	return true;
}

void MSG_TimeSlice10ms(void) {
	// sync found but the packet never ended (false sync, channel changed during the
	// reception): without this the radio can't send until another packet arrives
	if (msgStatus == RECEIVING && ++gMsgRxTimeout_10ms > 100) {
		BK4819_FskClearFifo();
		BK4819_FskEnableRx();
		gFSKWriteIndex = 0;
		msgStatus = READY;
	}
	if (MSG_ReplyDue(&gMsgAckCountdown_10ms))
		MSG_SendAck();
	if (gMsgPingDedup_10ms > 0)
		gMsgPingDedup_10ms--;
	if (MSG_ReplyDue(&gMsgPongCountdown_10ms)) {
		MSG_SendPong();
		if (gMsgPongRepeat) {
			gMsgPongRepeat = false;
			gMsgPongCountdown_10ms = 50 + MSG_Jitter(150);
		}
	}
}

void MSG_Init() {
	memset(rxMessage, 0, sizeof(rxMessage));
	memset(lastcMessage, 0, sizeof(lastcMessage));
	hasNewMessage = 0;
	msgStatus = READY;
	MSG_ExitCallsignEdit(false);
	#ifdef ENABLE_ENCRYPTION
		gRecalculateEncKey = true;
	#endif
}


// rough distance estimate from the RSSI of the received PONG (same model and
// constants as the K1/K10: -95 dBm at 1 km, 9 dB per doubling of distance)
static void MSG_FormatDistance(char *dst, uint8_t dstSize, int16_t rssi_dbm) {
	int32_t excess = -95 - rssi_dbm;
	int32_t whole  = excess / 9;
	int32_t frac   = excess - whole * 9;
	if (frac < 0) { frac += 9; whole -= 1; }
	int32_t m = 1000;
	if (whole >= 0) {
		if (whole > 8) whole = 8;
		m <<= whole;
	} else {
		if (whole < -10) whole = -10;
		m >>= (-whole);
	}
	m += m * frac / 9;
	if (m > 99000) m = 99000;
	if (m < 1000)
		snprintf(dst, dstSize, "%dm", (int)m);
	else
		snprintf(dst, dstSize, "%d.%dkm", (int)(m / 1000), (int)((m % 1000) / 100));
}

// payload = our callsign (non-empty: the packet is not sent with an empty payload)
static void MSG_FillCallsignPayload(void) {
	const uint8_t n = MSG_BuildCallPrefix((char *)dataPacket.data.payload);
	if (n > 0)
		dataPacket.data.payload[n - 1] = 0;     // without the ':'
	else
		dataPacket.data.payload[0] = '?';
}

void MSG_SendPing(void) {
	if (msgStatus != READY)
		return;     // packet coming in: don't touch the buffer
	MSG_ClearPacketBuffer();
	dataPacket.data.header = PING_PACKET;
	MSG_FillCallsignPayload();
	moveUP();
	strcpy(rxMessage[MSG_LINES - 1], "PING >");
	gUpdateDisplay = true;
	MSG_SendPacket();
}

void MSG_SendPong(void) {
	MSG_ClearPacketBuffer();
	dataPacket.data.header = PONG_PACKET;
	MSG_FillCallsignPayload();
	MSG_SendPacket();
	moveUP();
	strcpy(rxMessage[MSG_LINES - 1], RADIO_GetVfoState() == VFO_STATE_NORMAL ? "PONG >" : "PONG X");
	gUpdateDisplay = true;
}

void MSG_SendAck() {
	// in the future we might reply with received payload and then the sending radio
	// could compare it and determine if the messegage was read correctly (kamilsss655)
	MSG_ClearPacketBuffer();
	dataPacket.data.header = ACK_PACKET;
	// sending only empty header seems to not work, so set few bytes of payload to increase reliability (kamilsss655)
	memset(dataPacket.data.payload, 255, 5);
	MSG_SendPacket();
}

void MSG_HandleReceive(){
	if (dataPacket.data.header == ACK_PACKET) {
	#ifdef ENABLE_MESSENGER_DELIVERY_NOTIFICATION
		#ifdef ENABLE_MESSENGER_UART
			UART_printf("SVC<RCPT\r\n");
		#endif
		// the last message we sent: other lines may have arrived after it
		for (uint8_t i = ARRAY_SIZE(rxMessage); i-- > 0; )
			if (rxMessage[i][0] == '>' || rxMessage[i][0] == '+') {
				rxMessage[i][0] = '+';
				break;
			}
		gUpdateStatus = true;
		gUpdateDisplay = true;
	#endif
	} else if (dataPacket.data.header == PING_PACKET || dataPacket.data.header == PONG_PACKET) {
		if (dataPacket.data.header == PONG_PACKET) {
			// the K1 may answer twice: show each station once for each PING
			const uint8_t n = strlen((char *)dataPacket.data.payload);
			for (uint8_t i = ARRAY_SIZE(rxMessage); i-- > 0 && strncmp(rxMessage[i], "PING", 4) != 0; )
				if (strncmp(rxMessage[i], (char *)dataPacket.data.payload, n) == 0 && rxMessage[i][n] == ' ')
					return;
		}
		else if (gMsgPingDedup_10ms > 0)
			return;
		moveUP();
		if (dataPacket.data.header == PING_PACKET) {
			gMsgPingDedup_10ms = 300;
			snprintf(rxMessage[MSG_LINES - 1], PAYLOAD_LENGTH + 2, "PING< %s", dataPacket.data.payload);
		} else {
			char ds[8];
			MSG_FormatDistance(ds, sizeof(ds), gMsgLastRxRssiDbm);
			snprintf(rxMessage[MSG_LINES - 1], PAYLOAD_LENGTH + 2, "%s %s %d",
			         dataPacket.data.payload, ds, gMsgLastRxRssiDbm);
		}
		if (dataPacket.data.header == PING_PACKET) {
			// reply in a fixed slot taken from the trailing digits of our callsign
			// (IU2VTM01, IU2VTM02...), the same slots as the K1; random without digits
			uint8_t id = 0;
			for (uint8_t i = 0; i < sizeof(gEeprom.CALLSIGN) && MSG_IsCallChar(gEeprom.CALLSIGN[i]); i++) {
				const char c = gEeprom.CALLSIGN[i];
				id = (c >= '0' && c <= '9') ? (uint8_t)(id * 10 + (c - '0')) : 0;
			}
			gMsgPongCountdown_10ms = 50 + ((id > 0) ? ((id - 1) % 8) * 70 : MSG_Jitter(250));
			gMsgPongRepeat         = (id == 0);
			gMsgReplyFrequency     = gRxVfo->pRX->Frequency;
		}
		if (gScreenToDisplay != DISPLAY_MSG)
			hasNewMessage = 1;
		gUpdateStatus = true;
		gUpdateDisplay = true;
		return;
	} else {
		moveUP();
		if (dataPacket.data.header >= INVALID_PACKET) {
			snprintf(rxMessage[MSG_LINES - 1], PAYLOAD_LENGTH + 2, "ERROR: INVALID PACKET.");
		}
		else
		{
			#ifdef ENABLE_ENCRYPTION
				if(dataPacket.data.header == ENCRYPTED_MESSAGE_PACKET)
				{
					CRYPTO_Crypt(dataPacket.data.payload,
						PAYLOAD_LENGTH,
						dataPacket.data.payload,
						&dataPacket.data.nonce,
						gEncryptionKey);
				}
			#endif
			dataPacket.data.payload[PAYLOAD_LENGTH - 1] = 0;
			snprintf(rxMessage[MSG_LINES - 1], PAYLOAD_LENGTH + 2, "< %s", dataPacket.data.payload);
			#ifdef ENABLE_MESSENGER_UART
				UART_printf("SMS<%s\r\n", dataPacket.data.payload);
			#endif
		}

		if ( gScreenToDisplay != DISPLAY_MSG ) {
			hasNewMessage = 1;
			gUpdateStatus = true;
			gUpdateDisplay = true;
	#ifdef ENABLE_MESSENGER_NOTIFICATION
			gPlayMSGRing = true;
	#endif
		}
		else {
			gUpdateDisplay = true;
		}
	}

	// Tell the sender that we have received the message, after a delay so that its
	// radio is back in RX and with a random part so that two radios don't answer together
	if ((dataPacket.data.header == MESSAGE_PACKET || dataPacket.data.header == ENCRYPTED_MESSAGE_PACKET) &&
	    gEeprom.MESSENGER_CONFIG.data.ack)
	{
		gMsgAckCountdown_10ms = 50 + MSG_Jitter(150);
		gMsgReplyFrequency    = gRxVfo->pRX->Frequency;
	}
}

// ---------------------------------------------------------------------------------

// character number 'n' (press count) of a key, phone keypad layout
static char T9_GetChar(uint8_t key, uint8_t n) {
	if (keyboardType == NUMERIC)
		return '0' + key;
	if (key == 1)
		return ",.?!"[n % 4];
	// 3 letters on each key from 2, except 4 letters on 7 (pqrs) and 9 (wxyz)
	const char c = ((keyboardType == LOWERCASE) ? 'a' : 'A') + (key - 2) * 3 + (key > 7);
	return c + n % ((key == 7 || key == 9) ? 4 : 3);
}

void insertCharInMessage(uint8_t key) {
	const uint8_t max = MSG_InputMax();
	char c;
	if (key == KEY_0)
		c = (keyboardType == NUMERIC) ? '0' : ' ';
	else {
		if (prevKey == key) {
			// same key again: next letter in place of the last one
			prevLetter++;
			if (cIndex > 0)
				cIndex--;
		} else {
			prevLetter = 0;
			if (cIndex >= max)
				cIndex--;
		}
		c = T9_GetChar(key, prevLetter);
	}
	cMessage[cIndex] = c;
	if (cIndex < max)
		cIndex++;
	cMessage[cIndex] = '\0';
	if (keyboardType == NUMERIC)
		prevKey = prevLetter = 0;
	else
		prevKey = key;
}

void processBackspace() {
	cIndex = (cIndex > 0) ? cIndex - 1 : 0;
	cMessage[cIndex] = '\0';
	prevKey = 0;
    prevLetter = 0;
}

void  MSG_ProcessKeys(KEY_Code_t Key, bool bKeyPressed, bool bKeyHeld) {
	uint8_t state = bKeyPressed + 2 * bKeyHeld;

	if (state == MSG_BUTTON_EVENT_SHORT) {

		switch (Key)
		{
			case KEY_0:
			case KEY_1:
			case KEY_2:
			case KEY_3:
			case KEY_4:
			case KEY_5:
			case KEY_6:
			case KEY_7:
			case KEY_8:
			case KEY_9:
				if ( keyTickCounter > NEXT_CHAR_DELAY) {
					prevKey = 0;
    				prevLetter = 0;
				}
				insertCharInMessage(Key);
				keyTickCounter = 0;
				break;
			case KEY_STAR:
				keyboardType = (KeyboardType)((keyboardType + 1) % END_TYPE_KBRD);
				break;
			case KEY_F:
				processBackspace();
				break;
			case KEY_UP:
				// back toward the newest messages; there, with nothing written, the
				// last message sent comes back to be sent again or corrected
				if (gMsgEditCallsign)
					break;
				if (gMsgScroll > 0)
					gMsgScroll--;
				else if (cIndex == 0) {
					memcpy(cMessage, lastcMessage, PAYLOAD_LENGTH);
					cIndex = strlen(cMessage);
				}
				gUpdateDisplay = true;
				break;
			case KEY_DOWN:
				// older messages, when they are not all on the display
				if (!gMsgEditCallsign)
					gMsgScroll++;       // UI_DisplayMSG goes back to 0 after the oldest
				gUpdateDisplay = true;
				break;
			case KEY_MENU:
				if (gMsgEditCallsign)
					MSG_ExitCallsignEdit(true);
				else
					MSG_Send(cMessage);
				break;
			case KEY_EXIT:
				if (gMsgEditCallsign)
					MSG_ExitCallsignEdit(false);
				else
					gRequestDisplayScreen = DISPLAY_MAIN;
				break;

			default:
				AUDIO_PlayBeep(BEEP_500HZ_60MS_DOUBLE_BEEP_OPTIONAL);
				break;
		}

	} else if (state == MSG_BUTTON_EVENT_LONG) {

		switch (Key)
		{
			case KEY_F:
				MSG_Init();
				break;
			case KEY_UP:
				if (!gMsgEditCallsign)
					MSG_SendPing();
				break;
			case KEY_DOWN:
				if (!gMsgEditCallsign)
					MSG_EnterCallsignEdit();
				break;
			default:
				AUDIO_PlayBeep(BEEP_500HZ_60MS_DOUBLE_BEEP_OPTIONAL);
				break;
		}
	}

}

void MSG_ClearPacketBuffer()
{
	memset(dataPacket.serializedArray, 0, sizeof(dataPacket.serializedArray));
}

void MSG_Send(const char *cMessage){
	if (msgStatus != READY)
		return;     // packet coming in: don't touch the buffer
	if (cMessage[0] == 0) {     // nothing written: don't send the callsign alone
		AUDIO_PlayBeep(BEEP_500HZ_60MS_DOUBLE_BEEP_OPTIONAL);
		return;
	}
	MSG_ClearPacketBuffer();
	dataPacket.data.header = MESSAGE_PACKET;
	#ifdef ENABLE_ENCRYPTION
		if (gEeprom.MESSENGER_CONFIG.data.encrypt)
			dataPacket.data.header = ENCRYPTED_MESSAGE_PACKET;
	#endif
	// the callsign before each message, as on the K1. The last byte stays 0
	const uint8_t n = MSG_BuildCallPrefix((char *)dataPacket.data.payload);
	strncpy((char *)dataPacket.data.payload + n, cMessage, MAX_MSG_LENGTH - n);
	MSG_SendPacket();
}

void MSG_ConfigureFSK(bool rx)
{
	// REG_70
	//
	// <15>   0 Enable TONE1
	//        1 = Enable
	//        0 = Disable
	//
	// <14:8> 0 TONE1 tuning gain
	//        0 ~ 127
	//
	// <7>    0 Enable TONE2
	//        1 = Enable
	//        0 = Disable
	//
	// <6:0>  0 TONE2/FSK tuning gain
	//        0 ~ 127
	//
	// AFSK 1.2K only, like the UV-K1/K10 (interoperability)
	gEeprom.MESSENGER_CONFIG.data.modulation = MOD_AFSK_1200;

	static const BK4819_RegValue_t regs[] = {
		{BK4819_REG_70, (1u << 7) | 96},  // TONE2 enable, gain 96
		{BK4819_REG_72, 12389},           // TONE2 = 1200 baud
		// REG_58: FFSK 1200/1800 TX <15:13>=1 and RX <12:10>=7, RX gain 3 <9:8>,
		// RX bandwidth FFSK 1200/1800 <3:1>=1, FSK enable <0>
		{BK4819_REG_58, (1u << 13) | (7u << 10) | (3u << 8) | (1u << 1) | 1},
		{BK4819_REG_5A, 0x3072},          // sync bytes 0 & 1
		{BK4819_REG_5B, 0x576C},          // sync bytes 2 & 3
		{BK4819_REG_5C, 0x5625},          // CRC disabled
	};
	BK4819_WriteTable(regs, ARRAY_SIZE(regs));

	// set the almost full threshold
	if(rx)
		BK4819_WriteRegister(BK4819_REG_5E, (64u << 3) | (1u << 0));  // 0 ~ 127, 0 ~ 7

	// packet size .. sync + packet - size of a single packet

	uint16_t size = sizeof(dataPacket.serializedArray);
	if(rx)
		size = (((size + 1) / 2) * 2) + 2;             // round up to even, else FSK RX doesn't work

	BK4819_WriteRegister(BK4819_REG_5D, (size << 8));

	// clear FIFO's
	BK4819_FskClearFifo();

	// configure main FSK params
	BK4819_WriteRegister(BK4819_REG_59,
				(0u        <<       15) |   // 0/1     1 = clear TX FIFO
				(0u        <<       14) |   // 0/1     1 = clear RX FIFO
				(0u        <<       13) |   // 0/1     1 = scramble
				(0u        <<       12) |   // 0/1     1 = enable RX
				(0u        <<       11) |   // 0/1     1 = enable TX
				(0u        <<       10) |   // 0/1     1 = invert data when RX
				(0u        <<        9) |   // 0/1     1 = invert data when TX
				(0u        <<        8) |   // 0/1     ???
				((rx ? 0u : 15u) <<  4) |   // 0 ~ 15  preamble length .. bit toggling
				(1u        <<        3) |   // 0/1     sync length
				(0u        <<        0)     // 0 ~ 7   ???
				
	);

	// clear interupts
	BK4819_WriteRegister(BK4819_REG_02, 0);
}

#endif
