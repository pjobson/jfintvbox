# JFin TV Box

A full-screen video player for [Jellyfin](https://jellyfin.org), made for a TV
and a remote with six buttons. An air mouse's pointer works everywhere too.

Written in C++ and Qt Quick, with [libmpv](https://mpv.io) for playback.
Tested with Jellyfin 10.10.7 and 12.4.

## Notes

This project is entirely generated using [Claude](https://claude.com/claude-code), as an experiment.  I wanted to see how few prompts I could use to make a basic player which could be controlled by a very simple pointing device.  Check the [PROMPTS.md](PROMPTS.md) file for more information.

I have disabled Issues, I'm not taking any, I do not have the time.  Anyone can do a Pull request and I will probably accept it.

## Controls

| Button             | Browsing                           | Watching                                                           |
| ------------------ | ---------------------------------- | ------------------------------------------------------------------ |
| Arrows             | Move                               | Left/Right: seek (hold to go faster). Down: controls. Up: seek bar |
| Enter              | Open or play                       | Pause, or press the selected control                               |
| Escape / Backspace | Back, then the menu bar, then exit | Hide the controls, then stop                                       |

The controls include Delete, which erases the video's file from the server after
asking. It only shows up if your Jellyfin account may delete that video.

Text is entered with an on-screen keyboard. A real keyboard can type into it,
but its Backspace still means Back; use the on-screen Delete key.

## Signing in

On first start the player looks for servers on your network: it sends Jellyfin's
discovery broadcast and, if nothing answers, tries port 8096 on every address of
the local subnet. With one server it goes straight to signing in; with several
you choose. You can also type an address, which is needed for servers elsewhere.

Quick Connect comes first. "Use username and password" is one press away, and
is shown directly if the server has Quick Connect turned off.

The access token is kept in a file only your user can read
(`~/.var/app/io.github.pjobson.jfintvbox/config/jfintvbox/settings.ini`). The
password is never stored.

## Pages

- **Home**: My Media, Continue Watching and Recently Added.
- **Media**: your libraries. A folder's contents load 50 at a time as you
  scroll. Press Right at the edge of the grid for the `# A B C …` selector
  (when sorted by title). Press Up from the top row to sort by title, date
  added, date viewed or plays, ascending or descending. Each folder remembers
  its own choice; the defaults for the others are in Settings. Seasons and
  episodes stay in order.
- **Continue Watching**: the last 20 videos you haven't finished.
- **Recently Added**: the 50 newest videos.
- **Search**: finds videos, series and folders by name, in all libraries.
- **Settings**

Music, book, photo, live TV and playlist libraries are hidden.

## Building

Everything, including the compiler, comes from Flatpak:

```sh
flatpak remote-add --user --if-not-exists flathub https://dl.flathub.org/repo/flathub.flatpakrepo
flatpak-builder --user --install --force-clean --install-deps-from=flathub \
    build-flatpak io.github.pjobson.jfintvbox.yml
flatpak run io.github.pjobson.jfintvbox
```

The build runs the unit tests. Add `--windowed` to the last command to start in
a window, and `--env=JFINTVBOX_MPV_LOG=all=v` before the app ID to see mpv's log.

## Distributing

**A single file.** Good for your own TV boxes and for GitHub releases. There are
no automatic updates.

```sh
flatpak-builder --user --force-clean --repo=repo build-flatpak io.github.pjobson.jfintvbox.yml
flatpak build-bundle repo jfintvbox.flatpak io.github.pjobson.jfintvbox \
    --runtime-repo=https://dl.flathub.org/repo/flathub.flatpakrepo
# On the TV box:
flatpak install --user jfintvbox.flatpak
```

**Your own repository.** Gives users updates. Sign the build with
`--gpg-sign=KEY`, upload the `repo` directory to any static web host, and
publish a `.flatpakrepo` file pointing at it. See the
[Flatpak documentation](https://docs.flatpak.org/en/latest/hosting-a-repository.html).

**Flathub.** Before submitting, read the
[requirements](https://docs.flathub.org/docs/for-app-authors/requirements):

- Its generative AI policy says manifests "must not contain AI-generated or
  AI-assisted content". `io.github.pjobson.jfintvbox.yml` was written by an AI
  assistant, so it can't be submitted; a person has to write that one. The rest
  of the application must be disclosed as AI-generated, and reviewers may
  reject it for that. AI agents must not open the pull request either.
- The manifest there must fetch a tagged release rather than this directory.
- The metainfo file needs screenshots, at public URLs.

## License

GPL-3.0-or-later. See [LICENSE](LICENSE).
