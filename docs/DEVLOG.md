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
