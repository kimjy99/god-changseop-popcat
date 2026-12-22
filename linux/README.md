# God Changseop PopCat for Linux

## Build on Linux x86-64

On Debian or Ubuntu, install the build tools and development libraries.

```bash
sudo apt install build-essential pkg-config libgtk-3-dev libx11-dev
```

From this directory, compile the app with the bundled image frames.

```bash
gcc -O2 -s -nostartfiles player.c startup.S frames.S \
  -o ShinChangseop-PopCat-Linux-x86_64 \
  $(pkg-config --libs gtk+-3.0 x11)
```

Run `./ShinChangseop-PopCat-Linux-x86_64` in a graphical session. For a build downloaded from Releases, run `chmod +x ShinChangseop-PopCat-Linux-x86_64` first. Typing in other apps triggers the avatar on X11. On Wayland, focus the avatar window to make it react.
