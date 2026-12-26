#!/bin/sh
# Runs the real BETMAN TV Android app headless for the sports bar screen.
#   betman-tv.sh start <game pid>   boot it, open the app, shut it down when the game exits
#   betman-tv.sh sound on|off
SDK="$HOME/Library/Android/sdk"; ADB="$SDK/platform-tools/adb -s emulator-5554"
[ -x "$SDK/emulator/emulator" ] || exit 1
muted() { $ADB shell dumpsys audio | grep -A8 '^- STREAM_MUSIC:' | grep -q 'Muted: true'; }
case "$1" in
sound)
  [ -n "$2" ] && echo "$2" >/tmp/betman-tv.sound   # remembered while the app is still booting
  if [ "$2" = on ]; then muted && $ADB shell input keyevent KEYCODE_VOLUME_MUTE
  else muted || $ADB shell input keyevent KEYCODE_VOLUME_MUTE; fi ;;
start)
  unset HTTP_PROXY HTTPS_PROXY http_proxy https_proxy ALL_PROXY all_proxy
  # Keeps the TV alive for as long as this game runs: another game closing may shut the emulator down.
  while kill -0 "$2" 2>/dev/null; do
    if ! pgrep -f 'qemu-system.*betmantv' >/dev/null; then
      ANDROID_SDK_ROOT="$SDK" ANDROID_HOME="$SDK" nohup "$SDK/emulator/emulator" -avd betmantv -ports 5554,5555 \
        -no-window -share-vid -no-snapshot -no-boot-anim -no-metrics >/tmp/betman-emu.log 2>&1 &
      i=0; while [ "$($ADB shell getprop sys.boot_completed 2>/dev/null | tr -d '\r')" != 1 ]; do
        i=$((i+1)); { [ $i -gt 90 ] || ! kill -0 "$2" 2>/dev/null; } && break; sleep 2; done
      sleep 5
      $ADB shell monkey -p nz.co.betman.tv -c android.intent.category.LEANBACK_LAUNCHER 1 >/dev/null 2>&1
      sleep 5; "$0" sound "$(cat /tmp/betman-tv.sound 2>/dev/null || echo off)"
    fi
    sleep 3
  done
  # Leave it running if another copy of the game is still using it.
  pgrep -f 'UnrealEditor.*MadCraps\.uproject.* -game|UnrealEditor.*/MadCraps/unreal/Game/MadCraps\.uproject' >/dev/null || $ADB emu kill >/dev/null 2>&1 ;;
esac
