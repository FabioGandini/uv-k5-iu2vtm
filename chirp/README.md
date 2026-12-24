# CHIRP driver for the UV-K5 V1 (NUNU base, iu2vtm unified)

`chirp_iu2vtm.k5v1.nunu.chirp.messenger.EXPERIMENTAL.py` is derived from the
K5 driver of the `feature_messenger` branch (egzumer/F4HWN driver), adapted to
this firmware (NUNU / kamilsss655 base):

- key actions follow this firmware's list (VOX, ALARM and 1750 Hz included)
- VOX level and alarm mode are offered; the power on password is only in the
  menu of the radio; the F4HWN S0/S9 levels are not offered (here those bytes
  hold the RX AGC mode)
- the F4HWN-only settings are removed from the UI and the F4HWN memory block
  (0x1FF2+) is never written
- messenger settings: MsgRX, MsgACK, MsgEnc, EncKey (0x0F30, 10 chars padded
  with `_`); modulation is always AFSK 1200
- load it in CHIRP with File > Load Module, model "UV-K5 V1 (iu2vtm NUNU)"

Status: syntax checked only. Not tested against a real radio yet.
