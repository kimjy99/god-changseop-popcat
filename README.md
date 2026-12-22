![God Changseop PopCat opening and closing his mouth](assets/god-changseop-popcat.gif)

# God Changseop PopCat

The desktop apps open the avatar's mouth when you press a key. The VS Code extension reacts to edits in the active text editor.

## Desktop apps

Get the Linux x86-64 and Windows x64 executables from [GitHub Releases](https://github.com/kimjy99/god-changseop-popcat/releases).

- On Windows, double-click `ShinChangseop-PopCat.exe`.
- On Linux, run `chmod +x ShinChangseop-PopCat-Linux-x86_64`, then launch the file. The app uses GTK 3. It reacts to typing in other apps on X11. On Wayland, it reacts while its own window has focus.

## VS Code extension

Install [God Changseop PopCat](https://marketplace.visualstudio.com/items?itemName=kimjy99.shinchangseop-popcat) from the Visual Studio Marketplace. You can also search for `God Changseop PopCat` in the VS Code Extensions view.

After installing, open the Command Palette (`Ctrl+Shift+P`) and run:

- **God Changseop: Show in Panel** to open the avatar in a dockable panel.
- **God Changseop: Show Beside Editor** to open the avatar next to your code.
- **God Changseop: Change Expression** to choose Original, Smiling, Surprised, Smug, Worried, or Sleepy.

The avatar reacts to edits in the active text editor. To resize it, search for **God Changseop PopCat: Avatar Size** in VS Code Settings.

## Source

- [Linux desktop app](linux/)
- [Windows desktop app](windows/)
- [VS Code extension](vscode/)
