# FlightWall

A live map of the planes over your city, drawn in text, running as your Windows desktop wallpaper.

![FlightWall over Chennai](docs/demo.gif)

The animation above is the real renderer fed with live data (Chennai, radius 70 km), one frame every fifth of a second, with the mouse gliding onto a plane's name.

Planes are arrows coloured by height, with their callsign, type, altitude and speed. A radar sweep makes each plane glow as it
passes, dots run ahead of every plane to show where it is going, and the nearest one is picked out and written out in full
("IndiGo A321neo", and with routes on, "Singapore to Chennai" under it; other planes get a short "MAA>KUL"). The airport nearest the centre is drawn with its runways, and low planes close to it are tagged ARR or DEP.
A flight list runs down the right-hand side on wide screens (nearest first: callsign, airline, aircraft, height, speed, distance, and the route
when routes are on). Point the mouse at a plane on the map, at its name, or at a row of the list, and that plane gets its full card: airline and aircraft
written out, cities if routes are on, and its row lights up. The mouse only counts while it is over the bare desktop, because the wallpaper
sits behind your windows and lets clicks pass through, so it cannot receive mouse events itself and reads the pointer position instead.
Nothing important depends on it: touch and keyboard users get everything except the hover card.
The IN VIEW box also says which runway is in use: planes that are low and lined up with a runway tell which end they are landing on or taking off from
(for example "runway  ARR 07  DEP 07"), and an end counts for twenty minutes after the last plane was seen on it.
A plane squawking 7700 (emergency), 7600 (radio failure) or 7500 (hijack code) gets a blinking red banner across the top, red brackets, a "SQK" tag and a
"!" in the flight list, and a notification if it is within twice your radius. Those codes are sometimes set by mistake or in training, so FlightWall only
says what the code means. Notifications only come while the wallpaper is being drawn (it makes no extra requests to watch while a window covers it).
It sits behind your desktop icons and stops drawing when a window covers it.

Things you can change in the settings window (right-click the tray icon, then "Change location or look"): the colour theme (dark blue, amber, green radar,
grey, a colour-blind safe one, a light "paper" theme for bright desktops, ocean, sunset and neon); the text size; which screen it uses; what is written beside each plane; battery saving (at most 4 frames a second
on battery); a list of callsign starts or aircraft types you want a notification for (for example `IGO, B744`); and an opt-in
check for new versions; emergency alerts; and the daily list. The last page of the setup shows a preview with made-up planes, drawn by the same code as the wallpaper.

**Colour theme.** Right-click the tray icon, then "Colour theme", to change the look at once (the setup window has the same list). Changing it only repaints: it sends no new request to the plane service.

**My places.** Right-click the tray icon, then "My places": "Save this place" keeps the current city and radius (up to eight), and clicking a saved
place switches the wallpaper to it straight away. Useful if you move between home, hostel and hometown.

**The daily list.** FlightWall keeps a small text file, `spotter.txt` next to the program, with one line per day: how many aircraft and airlines flew over your circle,
the busiest hour, the highest, fastest and closest, the most seen airline and type. Tray icon, "Sightings", shows today so far. It counts aircraft in flight inside your
circle while the wallpaper is being drawn, so a day with the PC off is a short line; a plane seen before and after a restart is not counted twice, and if you switch places
that day's line mixes both. It stays on your PC and can be switched off in the settings; deleting the file is always safe.

## Install

1. Download `FlightWall-Setup.exe` from the [latest release](https://github.com/Dheirav/flightwall/releases/latest).
2. Double-click it. Windows may say "Windows protected your PC" because the file is not signed yet: choose **More info**, then **Run anyway**.
3. Type your city, pick how far to look, click **Install**.

To change the city later, right-click the small icon near the clock. To stop or remove it, see "Stopping it, or removing it" below.
Nothing is installed system-wide and no administrator rights are needed.

## If your desktop icons are showing (recent Windows 11)

On Windows 11 24H2 and later (I measured it on build 26200) the desktop is drawn in a new way, and FlightWall's picture can only be seen while the **desktop icons are hidden**.
This is not special to FlightWall: Lively Wallpaper and Wallpaper Engine have had the same trouble with these Windows versions.
With the icons showing, the picture is either missing or disappears the moment you press Windows+D, so FlightWall tells you with a message near the clock instead of leaving you with a blank desktop.

To hide the icons, click that message, or right-click the small FlightWall icon near the clock and choose **Hide desktop icons**. The same item shows them again. It does what
right-click on the desktop, View, Show desktop icons does, and it only happens when you ask. On Windows 10 and older Windows 11 versions the picture sits behind the icons and you do not need to do anything.

## Stopping it, or removing it

Pick the one you can find first. None of them needs administrator rights.

| I want to... | How |
|---|---|
| Stop it for now (my normal wallpaper comes back) | Right-click the small FlightWall icon near the clock (it may be behind the **^** arrow), then **Quit**. Or press the Windows key, type `flightwall`, and open **Stop FlightWall**. |
| Freeze it without quitting | Same icon, **Pause**. It stops drawing and stops using the internet. **Resume** brings it back. |
| Stop it starting with Windows | Same icon, untick **Start with Windows**. (It is off unless you ticked it during setup.) |
| Remove it completely | Same icon, **Uninstall FlightWall...**, or Windows key then `flightwall` then **Uninstall FlightWall**, or Settings > Apps > FlightWall. |
| Remove it when nothing else works | Task Manager, end `FlightWall.exe`, then delete the folder `%LocalAppData%\FlightWall` and the shortcuts named FlightWall in the Start menu and Startup folders. |

Uninstalling removes the program and your settings, the Start menu and Startup shortcuts, and its entry in Settings > Apps.
It installs no service, no driver, no scheduled task and nothing outside your own Windows user account, so nothing else is left behind. (I checked this by installing and uninstalling it on a real PC and looking for leftovers.)

If Windows Defender quarantines it, that is a false alarm that happens to new unsigned programs, but do not take my word for it:
the whole source is in this repository and you can build it yourself (below). Check the SHA-256 on the release page against your download.

## What you need

- Windows 10 (version 1903 or newer) or Windows 11, 64-bit. It does not run on Mac or Linux.
- An internet connection. No account and no other software.
- Planes only appear where volunteers run ADS-B receivers. Big cities are well covered, remote areas can be quiet.

## Where the data comes from, and what it sends

The program asks a free community service (adsb.fi, with adsb.lol as a backup) which planes are near a point. The only things sent
are that point and a distance. (If you turn on "Show where planes come from and are going", which is off by default, the airline callsigns of the
planes on screen are also sent, one at a time, to adsbdb.com to look up each flight's origin and destination. Routes are kept in memory only,
and a route is hidden if it cannot be right for where the plane actually is. adsbdb's route data comes with a no-copying notice, so see `NOTICE`.) They see your internet address, like any website would. There is no account, no tracking and nothing about your PC. The daily list and your saved places stay on your PC.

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
    FlightWall.exe --frame out --seq 40 --step 0.2 --cursor 1050,420 --cursor-end 1470,172 --fixture planes.json   # numbered pictures (how demo.gif is made)
    FlightWall.exe --frame out.bmp --bench 240                                            # how long a frame takes
    FlightWall.exe --install --startup --startmenu                                        # silent install using flightwall.ini next to it
    FlightWall.exe --uninstall
    FlightWall.exe --selftest report.txt       # the built-in checks; exit code 0 means they all passed
    FlightWall.exe --wizard --offscreen --page 3   # the setup window placed off the screen, installing and saving nothing, for screenshots

Settings and a log are in `%LOCALAPPDATA%\FlightWall\` (`flightwall.ini`, `flightwall.log`). The log says why it paused, which window
covered it, and which data source answered.

## Tests

`FlightWall.exe --selftest report.txt` runs the checks that have caught real bugs here: an empty sky read as a failed reply, the 180 degree
line, settings out of range, and the name and notification lookups. The GitHub workflow in `.github/workflows/ci.yml` builds the program on
Linux and runs these on a Windows machine for every push. Anything that draws on a real desktop (attaching behind the icons, pausing when a
window covers it) can only be checked by looking at a real screen.

## What is tested, and what is not

Tested on one Windows 11 PC: install, update, uninstall; screen sizes from 1280x720 to 5120x1440 (2 to 5 ms a frame); nine places
including the 180 degree line and both poles; running from a folder with non-English letters in its name.
Not tested: Windows 10, other people's PCs, multiple monitors, laptops on battery. If it misbehaves for you, open an issue and
attach `flightwall.log`.

## Credits

Coastlines: Natural Earth. Place names: GeoNames (CC BY 4.0). Runways: OurAirports. Planes: volunteers feeding adsb.fi and adsb.lol.
FlightWall is free software under the GNU GPL version 3 (see `LICENSE`).
