# The check of the player's JAR

A port is built from the player's own JAR, and many different copies of a game exist. The check says at once, before
the build tools are downloaded and without network, whether a copy works with the port. Code: `tools/check_jar.ps1` (choice
of the file, question), `tools/jar_answer.ps1` (the answers), `tools/jar_info.ps1` (reading a JAR, fingerprint).

## 1. The three answers

| Answer | When | Then |
|---|---|---|
| `Compatible` | the fingerprint of the game files, or the SHA-256 of the JAR, is in the port's list | the build goes on |
| `Not tested` | it is the right game, but the copy is not in the list | a warning and `Try it anyway? (y/N)`; only `y` goes on |
| `Not compatible` | another game, a version that the port refuses, a file that cannot be read | reason and advice, stop |

**Which game it is.** The class of the MIDlet (`GAME_MIDLET`) must be in the JAR, with two of these three signs: the name in
the manifest contains the title (letters and digits only), the manifest starts that class, the files of `GAME_FILES` are there. So a
repacked copy with another name or another starting class is still the right game, and a sequel with a similar name is not.

**Damaged files.** A file that is not a zip, or with an entry that cannot be unpacked, is refused. .NET does not compare the
CRC of the entries: for a copy that is not in the list `tar.exe` of Windows does (without it the translator finds the error later).

## 2. Which file

1. The file dropped on `build.bat` or named on its command line.
2. Otherwise the `.jar` files in `GAME_DATA` (a folder or a file), or in the port's folder. With several, the check takes the
   only one that can be built (copies with the same fingerprint count as one); with more than one it lists them and stops.

Explorer puts a dropped path in quotes only when it has a space, so `&` or `,` cuts the arguments; the check then reads the path
from the command line of `cmd.exe` (`%cmdcmdline%`), which still has it whole. The accepted JAR is copied to
`build\jar\<GAME_NAME>.jar`, so the build never sees the original path. The path of the **port's folder** cannot contain
`& % ^ ;` (CMake, Ninja or `cmd.exe` fail): the check says so. Spaces, `( )`, `!`, `'`, `,` and accents work.

## 3. The port's side

`build.bat` of a port sets `GAME_ROOT`, `GAME_NAME`, `GAME_TITLE`, `GAME_MIDLET` (`pkg/Game` for a class in a package),
`GAME_FILES`, `GAME_VERSIONS` (the list), `BUILD_ARGS` (its arguments) and `BUILD_DIR` (the current folder), and calls
`engine\build.bat`. When a double click or a dropped file started it, it waits for a key at the end, or the window would close
before the player can read.

The list is a text file, one entry per line, fields separated by `|`; lines that start with `#` are comments:

| Line | Meaning |
|---|---|
| `tested \| <hash> \| <game and version>` | a tested copy: fingerprint (preferred) or SHA-256 of the whole JAR |
| `other \| <title> \| <MIDlet class> \| <files> \| <address>` | the game of another port, recognized in the same way |
| `refuse-name \| <pattern> \| <reason>` | a version refused by its `MIDlet-Name` (`*` and `?` allowed) |
| `refuse-uses \| <text> \| <reason>` | a version refused because a class contains this text (a library that the engine lacks) |

## 4. Fingerprint

The same for copies that differ only in `META-INF/` (manifest, signatures):

1. every file entry outside `META-INF/` (in any case; names that end with `/` are folders) gives the line
   `<SHA-256 of its bytes, lower case><two spaces><name><LF>`;
2. the lines are sorted by their bytes and joined, in UTF-8 (names without the UTF-8 flag are read as ISO 8859-1);
3. the fingerprint is the SHA-256 of that text, 64 lower case digits.

The same by hand, in Git Bash, in a folder with the unpacked JAR without `META-INF`:

```sh
find . -type f | sed 's,^\./,,' | tr '\n' '\0' | xargs -0 sha256sum -t | LC_ALL=C sort | sha256sum
```

`powershell -ExecutionPolicy Bypass -File tools\jar_fingerprint.ps1 <folder>` prints the `tested` line of every JAR in a folder. Add
only copies that were really played with the port.

## 5. Tests

`port/tests/run-jar-tests.ps1` makes small JARs of an invented game (no game, compiler or JDK needed): every answer, yes, no and
no reply, damaged files, several JARs, and dropped files with difficult names, with the command line that Explorer uses.
