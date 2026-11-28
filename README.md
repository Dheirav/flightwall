# FlightWall

A live map of the planes over your city, drawn in text, running as your Windows desktop wallpaper.

![FlightWall over Chennai](docs/screenshot.png)

Planes are arrows coloured by height, with their callsign, type, altitude and speed. A radar sweep makes each plane glow as it
passes, dots run ahead of every plane to show where it is going, and the nearest one is picked out. The airport nearest the
centre is drawn with its runways. It sits behind your desktop icons and stops drawing when a window covers it.

## Install

1. Download `FlightWall-Setup.exe` from the Releases page.
2. Double-click it. Windows may say "Windows protected your PC" because the file is not signed yet: choose **More info**, then **Run anyway**.
3. Type your city, pick how far to look, click **Install**.

To change the city later, right-click the small icon near the clock. To remove it, use that same menu or Settings > Apps.
Nothing is installed system-wide and no administrator rights are needed.

If Windows Defender quarantines it, that is a false alarm that happens to new unsigned programs, but do not take my word for it:
the whole source is in this repository and you can build it yourself (below). Check the SHA-256 on the release page against your download.

## What you need

- Windows 10 (version 1903 or newer) or Windows 11, 64-bit. It does not run on Mac or Linux.
- An internet connection. No account and no other software.
- Planes only appear where volunteers run ADS-B receivers. Big cities are well covered, remote areas can be quiet.

## Where the data comes from, and what it sends

The program asks a free community service (adsb.fi, with adsb.lol as a backup) which planes are near a point. The only things sent
are that point and a distance. They see your internet address, like any website would. There is no account, no tracking and nothing about your PC.

Those services have their own rules. adsb.fi is for **personal, non-commercial use** and asks for credit; adsb.lol gives you
500 requests a day without a key. FlightWall asks about once every 10 seconds, uses adsb.lol only as a backup, and backs off if a
service says no. Please do not change that to hammer them, and do not sell this. See `NOTICE`.

This is decoration. Positions can be late or missing, so do not use it for navigation.

## Build it yourself

You need [Zig](https://ziglang.org) 0.14 (it cross-compiles to Windows, so a Linux or WSL shell is enough) and Node.js (only to refresh map data).

    ./build.sh              # writes dist/FlightWall.exe
    ZIG=/path/to/zig ./build.sh

The map data is already generated into `native/worlddata.c`. To refresh it: `tools/fetch-data.sh`, then `node tools/gen-data.js`.

Useful command-line switches, handy when changing the look without opening a window:

    FlightWall.exe --frame out.bmp --lat 13.08 --lon 80.27 --radius 25 --size 1920x1080   # one picture, no window
    FlightWall.exe --frame out.bmp --bench 240                                            # how long a frame takes
    FlightWall.exe --install --startup --startmenu                                        # silent install using flightwall.ini next to it
    FlightWall.exe --uninstall

Settings and a log are in `%LOCALAPPDATA%\FlightWall\` (`flightwall.ini`, `flightwall.log`). The log says why it paused, which window
covered it, and which data source answered.

## What is tested, and what is not

Tested on one Windows 11 PC: install, update, uninstall; screen sizes from 1280x720 to 5120x1440 (2 to 5 ms a frame); nine places
including the 180 degree line and both poles; running from a folder with non-English letters in its name.
Not tested: Windows 10, other people's PCs, multiple monitors, laptops on battery. If it misbehaves for you, open an issue and
attach `flightwall.log`.

## Credits

Coastlines: Natural Earth. Place names: GeoNames (CC BY 4.0). Runways: OurAirports. Planes: volunteers feeding adsb.fi and adsb.lol.
FlightWall is free software under the GNU GPL version 3 (see `LICENSE`).
