# Userspace development log

## 2026-12-01 — HDMI audio rate

The macOS `RECentralMAC.dmg` payload `libC877Driver.dylib` calls the
HDMI clock estimator from `CRXADV7604::ProcessHdmiAudioChanged`
(`0xa822`) and `AudioPin::initPin` (`0x2599b`). The estimator
(`0x24f98`) combines packed N and CTS from HDMI `0x5b–0x5f` with
the TMDS clock. The reads check ACR packet presence and clock stability.
`CV710_Win10Logo_Drv_x64_V3.0.64.118_Install.zip` contains
`avmu3_x64.sys`, whose `NewAUDInfoFrameF` path at `0x14004ee85`
dispatches a mixer update when a recognized rate changes.
`RECentral_1.3.0.116.17061201.zip` contains `C877Graph.dll` with
`GetCurrentAudioSampleRate` and `[Capture][SetFormat][DEBUG]: Set
Sample rate`. Its `recentral.exe` checks for a successful, nonzero rate
query before `Rebuild graph for Audio sample rate changed` (`0x405932`).

Userspace keeps the explicit Audio InfoFrame rate when present and uses
the read-only ACR fallback when a locked source supplies no explicit rate.
A failed read or unstable measurement preserves the previous rate without
confirming it. The SDL preview adopts a changed, confirmed rate before
queuing the next eligible audio packet and discards old queued samples.
SDL retains the host playback route and resamples from the new input
rate. Playback uses its current input rate while the source rate is
unknown. The full Windows graph rebuild and macOS active-pin reopen
sequence remain unverified in userspace.

Hardware checks pending include InfoFrame code zero at 44.1 and 48 kHz,
96 and 192 kHz sources, live rate changes, and reconnect playback.

## 2026-12-01 — Video format and standby

Windows `recentral.exe` compares width, height, progressive/interlaced
state and cadence at `0x4058f0–0x40591a` before it enters
`Rebuild graph for resolution changed` at `0x40596d`.
`StreamContentChanged` in the same binary names separate preview,
recording, timeshift and streaming graphs. In the macOS
`libC877Driver.dylib`, `GetInputResolution` calls
`Device::updateVideoInputFormat` at `0x2f778` and can call
`StartStream` at `0x2f80e`.

The userspace parser confirms scan mode as part of the active video
format and resets field-weave state on a format change. The SDL preview
recreates its texture on a confirmed raster or scan change, using the
format of the frame it receives for its status display. The loopback
writer renegotiates geometry and drops frames if the returned YUYV
layout cannot carry them. Its output contract remains complete woven
frames with `V4L2_FIELD_NONE`. Userspace follows incoming cadence
without a separate cadence-based graph rebuild. The existing four-unit
parser confirmation count is a local guard. The vendor files establish
format comparisons, with the receiver confirmation count unproven.

The Windows graph checks distinct status codes before `Show No Signal`
(`0x423a46`) and `Show Out Of Range` (`0x423acb`).
`/Configuration/General/StandbyOSD` is a binary string.
The driver loads separate `aver_custom_no_signal.bmp` and
`aver_custom_out_of_range.bmp` resources. On macOS,
`WorkTimerCallback` and `LockTimerCallback` set status flags
after 500 ms and 1000 ms timer setup respectively. Neither reference
establishes the card trigger delays or precedence. SDL keeps its
original standby messages and current timing, including the 500 ms
frame-liveness limit and 200 ms settle interval.

Hardware checks pending include 1080p↔720p, a same-raster scan switch,
50↔60 Hz, a loopback reader holding an old format, and missing and
unsupported HDMI signals during capture.

## 2026-12-01 — Source selection and CLI

The macOS `Device::setVideoInputSource` at `0x3a32` returns
early at `0x3a4c` when the requested source already matches the
current source. The macOS RECentral executable identifies a source
transition with `MAIN_INPUT_VIDEO_SOURCE_DID_CHANGED_NOTIFICATION`.
The CLI initializes HDMI during bootstrap. Both captured bootstrap
variants finish with IO registers `00=08`, `01=06`, `02=fc` and
`05=2c`, so the CLI no longer repeats those receiver writes after
capture has started. `-i hdmi` and the component warning remain
available.

The Windows INF sets `ENABLE_SCALER=1` and `UserEnableScaler=0`.
The Windows RECentral archive's `profile.xml` contains
`VideoSource Input="HDMI"` and recording presets such as
`Resolution="1920x1080"` and `Fps="30"` under other device profiles.
Userspace stays source-paced with conversion opt-in. Component
calibration, live receiver-table writes, hardware stream restarts
on source changes and the Windows recording and streaming graphs
remain outside the verified CLI behavior. Hardware verification of
cold startup and HDMI reconnect is pending.
