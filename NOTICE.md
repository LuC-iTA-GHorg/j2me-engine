# Notice

This is an **unofficial**, non-commercial project for game preservation and interoperability. It is **not
affiliated with, endorsed by or sponsored by** Oracle Corporation, Sun Microsystems, Nokia or any publisher
or developer of mobile games.

*Java*, *J2ME*, *Java ME* and *MIDP* are trademarks of their respective owners. *Nokia* is a trademark of
its owner. They are mentioned only to identify the platform this runtime is compatible with.

## What this repository contains

- A runtime written from scratch for this project (`port\src\`) and a translator (`port\tools\`).
- Documents that describe the engine.
- Small Java test classes written for this project (`port\tests\java\`), used only to check the translator
  against a standard JDK.
- Third-party components with their own licenses (see `README.md`).

## What this repository does NOT contain

- No game data: no JAR files, resources, images, sounds, music, texts or fonts of any game.
- No original program code and no decompiled code of any game.
- No game logic: the classes of a game are translated to C on the user's computer, at build time, from
  the user's own copy of the game. Do not commit or distribute those generated files.
- No code copied from Oracle's, Sun's or any vendor's J2ME implementation or from other emulators.

To use this software you must own the original game.
