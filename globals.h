/* IU2VTM: the global flags and counters, all in one structure.
 *
 * The Cortex-M0 needs a 4 byte constant and an instruction to get the address
 * of each separate global variable. With a single structure one address is
 * enough for a whole function: this alone saves more than 1 KB of flash.
 * The names used in the rest of the code are the same as before.
 *
 * The first 32 bytes are the cheapest to access: keep the most used there.
 */

#ifndef GLOBALS_H
#define GLOBALS_H

#include <stdbool.h>
#include <stdint.h>

struct VFO_Info_t;

typedef struct {
	uint8_t gBeepToPlay_;
	bool gUpdateDisplay_;
	uint8_t gCurrentCodeType_;
	uint8_t gScanCssState_;
	uint8_t    gCurrentFunction_;
	uint8_t    gInputBoxIndex_;
	uint8_t    gRequestDisplayScreen_;
	uint8_t    gUpdateStatus_;
	uint8_t    gScreenToDisplay_;
	int8_t     gScanStateDir_;
	bool       gFmRadioMode_;
	uint8_t    gVfoConfigureMode_;
	bool       gCssBackgroundScan_;
	bool       gWasFKeyPressed_;
	uint8_t    gDTMF_InputBox_Index_;
	bool       gEnableSpeaker_;
	uint8_t    gRequestSaveChannel_;
	bool       gIsInSubMenu_;
	uint8_t    gDTMF_ReplyState_;
	bool       gDTMF_InputMode_;
	uint8_t    gBatteryDisplayLevel_;
	uint8_t    gScannerSaveState_;
	uint8_t    gAskForConfirmation_;
	uint8_t    gNextMrChannel_;
	bool       gPttWasReleased_;
	volatile uint8_t    gSerialConfigCountDown_500ms_;
	uint8_t    gFSKWriteIndex_;
	bool       gMonitor_;
	uint8_t    gScanCssResultType_;
	volatile bool       gScheduleScanListen_;
	uint8_t    hasNewMessage_;
	bool       gRequestSaveVFO_;
	bool       gRxIdleMode_;
	uint8_t    gScanCssResultCode_;
	volatile bool       gScheduleDualWatch_;
	uint8_t    center_line_;

	struct VFO_Info_t *gRxVfo_;
	struct VFO_Info_t *gTxVfo_;
	struct VFO_Info_t *gCurrentVfo_;
	int        edit_index_;
	uint32_t   gScanFrequency_;
	int32_t    gSubMenuSelection_;
	uint32_t   gScanRangeStart_;
	uint32_t   gScanRangeStop_;

	uint16_t   gBacklightCountdown_;
	uint16_t   gBatteryVoltageAverage_;
	volatile uint16_t   gScanPauseDelayIn_10ms_;
	uint16_t   gDebounceCounter_;
	volatile uint16_t   gDualWatchCountdown_10ms_;
	volatile uint16_t   gFlashLightBlinkCounter_;
	uint16_t   gMenuCountdown_;
	uint16_t   gFM_RestoreCountdown_10ms_;
	volatile uint16_t   gPowerSave_10ms_;
	volatile uint16_t   gBatterySaveCountdown_10ms_;
	uint16_t   gBatteryCheckCounter_;

	bool       gDualWatchActive_;
	bool       gFlagReconfigureVfos_;
	uint8_t    gKeyReading1_;
	bool       gPttIsPressed_;
	bool       gScanUseCssResult_;
	uint8_t    gKeyInputCountdown_;
	uint8_t    gMenuListCount_;
	uint8_t    gRxReceptionMode_;
	bool       gScanSingleFrequency_;
	bool       g_CxCSS_TAIL_Found_;
	uint8_t    gDTMF_RX_live_timeout_;
	bool       gFlagResetVfos_;
	uint8_t    gFmRadioCountdown_500ms_;
	bool       gLowBatteryConfirmed_;
	bool       g_SquelchLost_;
	uint8_t    keyboardType_;
	bool       gFlagRefreshSetting_;
	uint8_t    gFoundCDCSS_;
	uint8_t    gFoundCTCSS_;
	bool       gKeyBeingHeld_;
	uint8_t    gMenuCursor_;
	bool       gRequestSaveSettings_;
	uint8_t    gScanChannel_;
	bool       gUpdateRSSI_;
	bool       g_CTCSS_Lost_;
	volatile int8_t     gFM_ScanState_;
	bool       gFlagEndTransmission_;
	uint8_t    gFlashLightState_;
	uint8_t    gKeypadLocked_;
	bool       gLowBattery_;
	volatile bool       gPowerSaveCountdownExpired_;
	bool       gRxVfoIsActive_;
	uint8_t    gScanDelay_10ms_;
	bool       gScanPauseMode_;
	bool       g_CDCSS_Lost_;
	bool       gAskToSave_;
	bool       gFlagAcceptSetting_;
	uint8_t    gKeyReading0_;
	volatile bool       gNextTimeslice_;
	volatile bool       gNextTimeslice_500ms_;
	uint8_t    gReducedService_;
	uint8_t    gScanProgressIndicator_;
	volatile uint8_t    boot_counter_10ms_;
	uint8_t    gCDCSSCodeType_;
	uint8_t    gDTMF_PreviousIndex_;
	bool       gEndOfRxDetectedMaybe_;
	bool       gFlagPrepareTX_;
	bool       gFlagSaveChannel_;
	volatile bool       gFlagTailNoteEliminationComplete_;
	volatile uint8_t    gFoundCDCSSCountdown_10ms_;
	volatile uint8_t    gFoundCTCSSCountdown_10ms_;
	uint8_t    gKeyLockCountdown_;
	bool       gLowBatteryBlink_;
	bool       gPttWasPressed_;
	bool       gRecalculateEncKey_;
	bool       gScanKeepResult_;
	volatile bool       gSchedulePowerSave_;
	uint8_t    gShowChPrefix_;
	volatile bool       gTxTimeoutReached_;
	volatile uint8_t    gVFOStateResumeCountdown_500ms_;
	bool gMuteMic_;
	volatile bool gNextTimeslice40ms_;
	uint8_t keyTickCounter_;
	uint8_t msgStatus_;
	uint8_t gPttDebounceCounter_;
	bool gFlagSaveSettings_;
	bool gFlagSaveVfo_;
	uint8_t gBackup_CROSS_BAND_RX_TX_;
	uint8_t gBatteryVoltageIndex_;
	bool gPlayMSGRing_;
	uint8_t gPlayMSGRingCount_;
	volatile uint16_t gMsgPongCountdown_10ms_;
	volatile uint16_t gMsgAckCountdown_10ms_;
	uint8_t scanHitCount_;
	uint8_t stepSetting_;
	volatile bool gScheduleFM_;
	bool gF_LOCK_;
	volatile uint16_t gTailNoteEliminationCountdown_10ms_;
	volatile uint16_t gTxTimerCountdown_500ms_;
	uint16_t lowBatteryCountdown_;
	uint16_t gBatteryCurrentVoltage_;
} Globals_t;

extern Globals_t G;

#define gCurrentFunction                     G.gCurrentFunction_
#define gInputBoxIndex                       G.gInputBoxIndex_
#define gRequestDisplayScreen                G.gRequestDisplayScreen_
#define gUpdateStatus                        G.gUpdateStatus_
#define gScreenToDisplay                     G.gScreenToDisplay_
#define gScanStateDir                        G.gScanStateDir_
#define gFmRadioMode                         G.gFmRadioMode_
#define gVfoConfigureMode                    G.gVfoConfigureMode_
#define gCssBackgroundScan                   G.gCssBackgroundScan_
#define gWasFKeyPressed                      G.gWasFKeyPressed_
#define gDTMF_InputBox_Index                 G.gDTMF_InputBox_Index_
#define gEnableSpeaker                       G.gEnableSpeaker_
#define gRequestSaveChannel                  G.gRequestSaveChannel_
#define gIsInSubMenu                         G.gIsInSubMenu_
#define gDTMF_ReplyState                     G.gDTMF_ReplyState_
#define gDTMF_InputMode                      G.gDTMF_InputMode_
#define gBatteryDisplayLevel                 G.gBatteryDisplayLevel_
#define gScannerSaveState                    G.gScannerSaveState_
#define gAskForConfirmation                  G.gAskForConfirmation_
#define gNextMrChannel                       G.gNextMrChannel_
#define gPttWasReleased                      G.gPttWasReleased_
#define gSerialConfigCountDown_500ms         G.gSerialConfigCountDown_500ms_
#define gFSKWriteIndex                       G.gFSKWriteIndex_
#define gMonitor                             G.gMonitor_
#define gScanCssResultType                   G.gScanCssResultType_
#define gScheduleScanListen                  G.gScheduleScanListen_
#define hasNewMessage                        G.hasNewMessage_
#define gRequestSaveVFO                      G.gRequestSaveVFO_
#define gRxIdleMode                          G.gRxIdleMode_
#define gScanCssResultCode                   G.gScanCssResultCode_
#define gScheduleDualWatch                   G.gScheduleDualWatch_
#define center_line                          G.center_line_
#define gDualWatchActive                     G.gDualWatchActive_
#define gFlagReconfigureVfos                 G.gFlagReconfigureVfos_
#define gKeyReading1                         G.gKeyReading1_
#define gPttIsPressed                        G.gPttIsPressed_
#define gScanUseCssResult                    G.gScanUseCssResult_
#define gKeyInputCountdown                   G.gKeyInputCountdown_
#define gMenuListCount                       G.gMenuListCount_
#define gRxReceptionMode                     G.gRxReceptionMode_
#define gScanSingleFrequency                 G.gScanSingleFrequency_
#define g_CxCSS_TAIL_Found                   G.g_CxCSS_TAIL_Found_
#define gDTMF_RX_live_timeout                G.gDTMF_RX_live_timeout_
#define gFlagResetVfos                       G.gFlagResetVfos_
#define gFmRadioCountdown_500ms              G.gFmRadioCountdown_500ms_
#define gLowBatteryConfirmed                 G.gLowBatteryConfirmed_
#define g_SquelchLost                        G.g_SquelchLost_
#define keyboardType                         G.keyboardType_
#define gFlagRefreshSetting                  G.gFlagRefreshSetting_
#define gFoundCDCSS                          G.gFoundCDCSS_
#define gFoundCTCSS                          G.gFoundCTCSS_
#define gKeyBeingHeld                        G.gKeyBeingHeld_
#define gMenuCursor                          G.gMenuCursor_
#define gRequestSaveSettings                 G.gRequestSaveSettings_
#define gScanChannel                         G.gScanChannel_
#define gUpdateRSSI                          G.gUpdateRSSI_
#define g_CTCSS_Lost                         G.g_CTCSS_Lost_
#define gFM_ScanState                        G.gFM_ScanState_
#define gFlagEndTransmission                 G.gFlagEndTransmission_
#define gFlashLightState                     G.gFlashLightState_
#define gKeypadLocked                        G.gKeypadLocked_
#define gLowBattery                          G.gLowBattery_
#define gPowerSaveCountdownExpired           G.gPowerSaveCountdownExpired_
#define gRxVfoIsActive                       G.gRxVfoIsActive_
#define gScanDelay_10ms                      G.gScanDelay_10ms_
#define gScanPauseMode                       G.gScanPauseMode_
#define g_CDCSS_Lost                         G.g_CDCSS_Lost_
#define gAskToSave                           G.gAskToSave_
#define gFlagAcceptSetting                   G.gFlagAcceptSetting_
#define gKeyReading0                         G.gKeyReading0_
#define gNextTimeslice                       G.gNextTimeslice_
#define gNextTimeslice_500ms                 G.gNextTimeslice_500ms_
#define gReducedService                      G.gReducedService_
#define gScanProgressIndicator               G.gScanProgressIndicator_
#define boot_counter_10ms                    G.boot_counter_10ms_
#define gCDCSSCodeType                       G.gCDCSSCodeType_
#define gDTMF_PreviousIndex                  G.gDTMF_PreviousIndex_
#define gEndOfRxDetectedMaybe                G.gEndOfRxDetectedMaybe_
#define gFlagPrepareTX                       G.gFlagPrepareTX_
#define gFlagSaveChannel                     G.gFlagSaveChannel_
#define gFlagTailNoteEliminationComplete     G.gFlagTailNoteEliminationComplete_
#define gFoundCDCSSCountdown_10ms            G.gFoundCDCSSCountdown_10ms_
#define gFoundCTCSSCountdown_10ms            G.gFoundCTCSSCountdown_10ms_
#define gKeyLockCountdown                    G.gKeyLockCountdown_
#define gLowBatteryBlink                     G.gLowBatteryBlink_
#define gPttWasPressed                       G.gPttWasPressed_
#define gRecalculateEncKey                   G.gRecalculateEncKey_
#define gScanKeepResult                      G.gScanKeepResult_
#define gSchedulePowerSave                   G.gSchedulePowerSave_
#define gShowChPrefix                        G.gShowChPrefix_
#define gTxTimeoutReached                    G.gTxTimeoutReached_
#define gVFOStateResumeCountdown_500ms       G.gVFOStateResumeCountdown_500ms_
#define gRxVfo                               G.gRxVfo_
#define gTxVfo                               G.gTxVfo_
#define gCurrentVfo                          G.gCurrentVfo_
#define edit_index                           G.edit_index_
#define gScanFrequency                       G.gScanFrequency_
#define gSubMenuSelection                    G.gSubMenuSelection_
#define gScanRangeStart                      G.gScanRangeStart_
#define gScanRangeStop                       G.gScanRangeStop_
#define gBacklightCountdown                  G.gBacklightCountdown_
#define gBatteryVoltageAverage               G.gBatteryVoltageAverage_
#define gScanPauseDelayIn_10ms               G.gScanPauseDelayIn_10ms_
#define gDebounceCounter                     G.gDebounceCounter_
#define gDualWatchCountdown_10ms             G.gDualWatchCountdown_10ms_
#define gFlashLightBlinkCounter              G.gFlashLightBlinkCounter_
#define gMenuCountdown                       G.gMenuCountdown_
#define gFM_RestoreCountdown_10ms            G.gFM_RestoreCountdown_10ms_
#define gPowerSave_10ms                      G.gPowerSave_10ms_
#define gBatterySaveCountdown_10ms           G.gBatterySaveCountdown_10ms_
#define gBatteryCheckCounter                 G.gBatteryCheckCounter_

#define gBeepToPlay                          G.gBeepToPlay_
#define gUpdateDisplay                       G.gUpdateDisplay_
#define gCurrentCodeType                     G.gCurrentCodeType_
#define gScanCssState                        G.gScanCssState_
#define gMuteMic                             G.gMuteMic_
#define gNextTimeslice40ms                   G.gNextTimeslice40ms_
#define keyTickCounter                       G.keyTickCounter_
#define msgStatus                            G.msgStatus_
#define gPttDebounceCounter                  G.gPttDebounceCounter_
#define gFlagSaveSettings                    G.gFlagSaveSettings_
#define gFlagSaveVfo                         G.gFlagSaveVfo_
#define gBackup_CROSS_BAND_RX_TX             G.gBackup_CROSS_BAND_RX_TX_
#define gBatteryVoltageIndex                 G.gBatteryVoltageIndex_
#define gPlayMSGRing                         G.gPlayMSGRing_
#define gPlayMSGRingCount                    G.gPlayMSGRingCount_
#define gMsgPongCountdown_10ms               G.gMsgPongCountdown_10ms_
#define gMsgAckCountdown_10ms                G.gMsgAckCountdown_10ms_
#define scanHitCount                         G.scanHitCount_
#define stepSetting                          G.stepSetting_
#define gScheduleFM                          G.gScheduleFM_
#define gF_LOCK                              G.gF_LOCK_
#define gTailNoteEliminationCountdown_10ms   G.gTailNoteEliminationCountdown_10ms_
#define gTxTimerCountdown_500ms              G.gTxTimerCountdown_500ms_
#define lowBatteryCountdown                  G.lowBatteryCountdown_
#define gBatteryCurrentVoltage               G.gBatteryCurrentVoltage_

#endif
