# Prompts

The prompts used to generate this project with [Claude Code](https://claude.com/claude-code),
in order and in their original wording. Times are local. Pasted text is shown in
code blocks. The server address and login details are redacted. Slash commands,
system messages and prompts unrelated to the project are left out.

## Session 1: building the player

### 2026-12-27 17:11

```text
This project is for a Jellyfin player.  

I've found most of the ones available to be lacking.

This will be for videos only for now.

This will be distributed by a flatpak, I'm not sure what needs to happen for that.

The player should allow the user to login with username/password OR quick connect.

Jellyfin Documentation is here: https://jellyfin.org/docs/

The player should be controlled with an air mouse style controller with a very limited number of buttons for keys.  Available buttons are:

* Up
* Down
* Left
* Right
* Enter
* Escape / Backspace - Escape and Backspace are going to be the same for this player.

There should be several pages:

* Home
  * My Media
  * Continue Watching
  * Recently Added
* Media
  * Should have a list all folders 50 at a time.
  * #/A/B/C/D/E... selector on the right
  * Each folder should have a thumbnail.
  * Each folder should open up its contents.
* Continue Watching
  * Should have the last 20 videos which are not completely watched.
* Recently Added
  * Should have the last 50 added videos.
* Settings
```

### 2026-12-27 17:39

> For login it should default to quick connect and fall-back with username/password.

### 2026-12-27 17:39

> Further I'd like it to scan the current network for jellyfin servers, so the user doesn't need to enter one first thing.

### 2026-12-27 18:10

> Some errors on run:

```text
flatpak run io.github.pjobson.jfintvbox
F: /run/user/1000/.flatpak/io.github.pjobson.jfintvbox/xdg-run/pulse is not a symlink to "../../flatpak/pulse" as expected: readlinkat: Invalid argument
Gtk-Message: 18:01:25.493: Failed to load module "xapp-gtk3-module"
Qt: Session management error: Could not open network socket
Failed to open VDPAU backend libvdpau_radeonsi.so: cannot open shared object file: No such file or directory
Failed to open VDPAU backend libvdpau_radeonsi.so: cannot open shared object file: No such file or directory
Failed to open VDPAU backend libvdpau_radeonsi.so: cannot open shared object file: No such file or directory
Failed to open VDPAU backend libvdpau_radeonsi.so: cannot open shared object file: No such file or directory
qrc:/qt/qml/JFinTVBox/Card.qml:24:9: QML Image: Error decoding: http://[redacted]:8096/Items/be141b8558a9992a5e8dc74e71e8c94f/Images/Primary?tag=3ecc9b87860d33cd90f10ac1b5608114&fillWidth=343&fillHeight=193&quality=90: Unsupported image format
qrc:/qt/qml/JFinTVBox/Card.qml:24:9: QML Image: Error decoding: http://[redacted]:8096/Items/cc20e51b641ab3bf207b16316761f6b2/Images/Primary?tag=40baa9f59661da9bc25a4dd041377a82&fillWidth=343&fillHeight=193&quality=90: Unsupported image format
```

### 2026-12-27 18:18

> In the buttons: Start Over, Play/Pause, Audio, Subtitles.  Add one for Delete, if delete is pressed it should prompt the uesr to verify.

### 2026-12-27 18:26

> If delete is clicked, it should default on Delete instead of Keep.

### 2026-12-27 18:45

> I'd like the time to be set the same as the system, if possible.  This machine's time is 24hour, the program displays AM/PM.

### 2026-12-27 18:48

```text
flatpak run io.github.pjobson.jfintvbox
Gtk-Message: 18:48:35.800: Failed to load module "xapp-gtk3-module"
```

### 2026-12-27 20:43

> I'd like "jfinbox.png" to be the icon for this project.

### 2026-12-27 20:49

```text
flatpak run io.github.pjobson.jfintvbox
MESA-EGL: warning: DRI3 error: Could not get DRI3 device
MESA-EGL: warning: Ensure your X server supports DRI3 to get accelerated rendering
Failed to open VDPAU backend libvdpau_nvidia.so: cannot open shared object file: No such file or directory
```

### 2026-12-27 20:50

> Machine has no video card and throws that error.

### 2026-12-27 21:51

> Add a Search feature to the left of Settings at the top.

## Session 2: versions and sorting

### 2026-12-27 22:06

> Make the version 0.0.1

### 2026-12-27 22:06

> Create a git tag for 0.0.1

### 2026-12-28 03:33

> When you're in the media viewer, I'd like two options at the top for sort: 1. Title/Date Added/Date Viewed/Plays, 2. Ascending/Descending.  Then of couse when these are modified the list should also be modified.  In Settings there should also be defaults for these which the user can set.

### 2026-12-28 03:47

> Bump the version to 0.0.2 and build the flatpak.

### 2026-12-28 03:50

> Make a 0.0.2 tag.

### 2026-12-28 03:51

> flatpak run io.github.pjobson.jfintvbox still shows the old version w/o the changes to sorting.

### 2026-12-28 03:56

> The sort options should be saved per each one set.  So if I'm in the main list and set the sort it should be saved, if I'm in a media folder with a bunch of files and change it, it should be saved, if I'm in a different media folder it should be saved.  It shouldn't be global, the only global is for when it isn't set by the user.
