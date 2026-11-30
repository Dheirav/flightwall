# Sending FlightWall to someone

Send them one file: **FlightWall-Setup.exe** (about 2.1 MB, version 1.3). It is the wizard and the wallpaper in one program.

## What they do
1. Save the file and double-click it.
2. Windows may say **"Windows protected your PC"**. This is normal for any program from someone it does not know
   (it is not signed; a signing certificate costs money every year). Click **More info**, then **Run anyway**.
3. The wizard asks for their city (type its name), how far to look, and the look they like. Then **Install**.
4. The planes appear behind their desktop icons within a few seconds.

They can delete the downloaded file after installing. To change the city later: right-click the small FlightWall
icon near the clock, then "Change location or look". To stop it: that menu, "Quit", or type `flightwall` in the Start menu and open "Stop FlightWall". To remove it: that menu, "Uninstall FlightWall...", the Start menu entry of the same name, or Settings > Apps. (The README has the full list.)

## If the desktop icons are showing
On recent Windows 11 (24H2 and later) the planes only show while the desktop icons are hidden. FlightWall tells them with a message near the clock; clicking it, or the item
"Hide desktop icons" in the FlightWall icon menu, hides them (the same item shows them again). Nothing is hidden unless they ask. Older Windows versions need nothing.

More help, including how to read the log and what each Windows warning means, is in the "Troubleshooting" section of the README.

## If Windows Defender quarantines it
Unsigned programs that few people have downloaded are sometimes flagged by Defender's cloud check, even when they are fine.
It happened once (a Trojan-category quarantine on a friend's PC), while a Defender scan on the author's PC found nothing.
- Do not allow or restore it unless you trust whoever sent it.
- To report a false positive: Microsoft Security Intelligence, "Submit a file", upload FlightWall-Setup.exe.
- "Start FlightWall when I sign in" is off by default in the wizard for this reason; tick it only if wanted.
- The real fix is a code-signing certificate (not done yet).

## What they need
- Windows 10 (version 1903 or newer) or Windows 11, 64-bit. On older Windows 10 builds it works, but a Windows user name with non-English letters can stop it finding its settings. (Not Mac or Linux: sitting behind the desktop icons is a Windows trick.)
- An internet connection. No account, no sign-up, no other software.
- Planes only show where volunteers run ADS-B receivers. Big cities in most countries are well covered; remote areas
  can be quiet.

## Things to tell them
- **Only one animated wallpaper at a time.** Lively, Wallpaper Engine, ConwayClock and FlightWall all sit in the same
  place and hide each other. Switch the other one off first.
- **What leaves their PC:** only a point on the map and a distance (the city they picked), sent to adsb.fi, or to adsb.lol if
  adsb.fi is down, to ask "which planes are near here". Their internet address is visible to those services, as with any
  website. No name, no PC details, no account.
- **Routes are optional and off by default.** If someone ticks "Show where planes come from and are going", the airline callsign of each plane
  on screen (for example IGO1344) is also sent to adsbdb.com, which answers with the flight's origin and destination. That tells adsbdb roughly
  which region they are watching, and their internet address. Nothing is saved: answers live in memory only. adsbdb's route data comes with a
  no-copying notice from its authors, and adsbdb states no usage terms, so this is a grey area until its maintainer answers.
- **The data terms (read from the services' own pages on 28 Nov 2026):**
  - adsb.fi: personal, non-commercial use only; you must cite adsb.fi and link https://adsb.fi (the wizard and header do);
    limit 1 request per second per internet address (this program makes about one every 10 seconds); no selling or licensing the data.
  - adsb.lol: ODbL licence; without a key only **500 requests a day per internet address**, so it is only the backup and the
    program stops using it after 400 a day. A program that asked every 10 seconds would use 500 in about 80 minutes.
  - airplanes.live is not used: it answers 403 to this program and its terms could not be read.
  - Keep it free and non-commercial. Selling it, or bundling it in something paid, would need permission from adsb.fi.
  - If a service says "too many requests" or "forbidden", the program leaves it alone for 15 minutes instead of retrying.
- **Not for navigation.** Positions can be late, wrong or missing, and some aircraft are hidden from public feeds.
- **Cost:** about 25 MB of memory. Drawing an animation frame takes about 3 ms at 1080p (measured), so roughly 2.5 percent of
  one processor core at the default 8 frames a second, and nothing at all when it pauses itself because a window covers
  the desktop, the PC is locked, or the screen is off.
- **If desktop icons are switched off** Windows draws the desktop differently, and FlightWall notices and sits at the bottom
  of the screen instead of behind the icons (it switches back by itself if icons are turned on).
- Some antivirus programs distrust any new, unsigned program. If one blocks it, it is a false alarm, but they should
  decide that themselves.

## What is new in this version
- The setup's last page shows a preview of the map before you install.
- Choose which screen it uses, a colour-blind safe theme, and battery saving.
- The nearest plane is written out in full ("IndiGo A321neo"); low planes near the airport are tagged ARR or DEP.
- Optional notifications when a callsign start or aircraft type you list appears (for example IGO, B744).
- Optional check for new versions (asks GitHub; off unless you tick it, also in the tray menu).
- The city search covers every place of 15,000 people or more.
- A flight list on the right of wide screens (turn it off in the settings), and hovering a plane, its name or a list row shows its full details. Hover only works while the mouse is over the bare desktop.
- Optional routes (where each plane came from and is going), off by default.
- A "My places" list in the tray menu to switch between saved cities (home, hostel, hometown).
- A blinking red banner, red brackets and a notification when a plane squawks 7700, 7600 or 7500 (the codes can be set by mistake, so it only says what they mean).
- Which runway is in use, in the IN VIEW box, from the planes that are landing or taking off.
- More colour themes, including a light one ("paper") for bright desktops, and a "Colour theme" entry in the tray menu to change it at once.
- A small daily list of what flew over, kept on their own PC in `spotter.txt` (tray icon, "Sightings"); it can be switched off in the settings.

## What it shows
A map of their region in text, with the planes as arrows coloured by altitude, a radar sweep that makes planes glow as it
passes, range rings with distances, a pulse from the centre, blinking airport codes, waves on the sea, trails behind each
plane and dots moving ahead of it, labels that decode when a plane first appears, the nearest plane picked out, and a
small panel counting planes by altitude. Planes in real life cross a map this size very slowly, so the motion on screen
is mostly the radar and effects, not the planes themselves.

## Credits (keep these if you share it)
- Coastlines and the big-city list: Natural Earth (public domain).
- Place names on the map: GeoNames, https://www.geonames.org, licence CC BY 4.0.
- Runways: OurAirports, https://ourairports.com (public domain).
- Aircraft positions: volunteers feeding adsb.fi (https://adsb.fi) and adsb.lol (ODbL).

## What was tested (28 Nov 2026, one Windows 11 PC) and what was not
Tested: install, run, update over a running copy, uninstall; screen sizes from 1280x720 to 5120x1440 (2 to 5 ms a frame);
nine places including the 180 degree line, both poles and the open Pacific, with no crashes; live data from adsb.fi and the
adsb.lol backup; starting from a folder with Hindi and Chinese letters in its name; Defender scan of the file on that PC (clean).
Not tested: Windows 10, other people's PCs, multiple monitors (it uses the first one; `monitor=1` in the settings file picks
another), laptops on battery, remote desktop, a Windows user name with non-English letters during a real install, how
SmartScreen behaves elsewhere. One friend's Defender quarantined an earlier build (see above).

## For the developer
- Build: `./build.sh` (Zig from WSL, no Windows toolchain). Data: `node tools/gen-data.js`. Icon: `node tools/gen-icon.js`.
- `FlightWall.exe --install [--startup] [--startmenu]` installs silently using the `flightwall.ini` next to it;
  `--uninstall` removes everything; `--frame out.bmp [--lat --lon --radius --size WxH --theme]` saves one picture
  without opening a window; `--quit` stops the running wallpaper.
- Settings and log: `%LOCALAPPDATA%\FlightWall\flightwall.ini` and `flightwall.log`.
