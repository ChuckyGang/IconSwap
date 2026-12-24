# IconSwapGlow

Gives old, plain Amiga icons the picture of a GlowIcon, many at a time.

You installed GlowIcons, but the kit has no icons for half of your drawers, and
now the disk is a mix of two styles. IconSwapGlow goes through all icons, suggests a
GlowIcon for each old one, shows you both pictures, and replaces the ones you
tick.

https://github.com/ChuckyGang/IconSwapGlow

## Using it

1. **Fix**: choose the disk or drawer with the old icons.
2. **Icons**: choose a drawer that has GlowIcons, for example another Workbench
   partition or the GlowIcons drawer of a CD. **Add...** adds more of them; the
   first one wins when several have the same icon.
3. Look through the list. Click a line to see the icon as it is **now** and the
   **new** one.
4. Press **Replace**. **Undo** takes it back.

What an icon gets:

| In the list | |
|---|---|
| same name | the collection has a GlowIcon with this name and of this kind |
| default icon | nothing has the name, so it gets the default icon for its kind |
| picked | you chose the picture |
| nothing found | left alone |

* **Drawers, Programs, Documents, Disks** decide which icons are listed.
* **Default if no match** turns the default icon on or off.
* **Pick icon...** shows the collection as pictures. The one you choose is used
  for all selected lines. Shift-click selects a range, Ctrl-click adds one line,
  Ctrl-A selects all.
* The space bar ticks and unticks the selected lines.
* NewIcons are listed but not ticked, as they have colours already.

## Default icons

IconSwapGlow comes without icons of its own. You choose which ones are your
defaults, and it remembers them:

* **Defaults...** shows them, one for each kind. **Choose...** picks one from
  the collection as pictures, **Clear** removes it.
* **Fill the empty ones from...** looks through a drawer or disk, for example a
  Workbench with GlowIcons, and takes the default icons it has (`def_drawer`,
  `def_tool`...). The ones you have set already stay.
* In the **Pick icon...** window, **Make default** makes the picture you clicked
  the default for the kind shown at the top left.

They are ordinary icon files in the drawer `ENVARC:IconSwapGlow`, so you can also
copy a GlowIcon there yourself, with one of these names:

`def_drawer.info`, `def_tool.info` (programs), `def_project.info` (documents),
`def_disk.info`, `def_trashcan.info`

With a default set you do not need a collection at all. Without one, the
`def_drawer`, `def_tool`... of the collection is used if it has it.

## Exporting a pack

**Export...** saves all GlowIcons of a disk or drawer in a drawer of their own, to
use on another Amiga: choose that drawer under **Icons** there. First choose
where the icons are, then where to save them. IconSwapGlow never writes over
anything: if the drawer you choose is not empty, it makes a new drawer `IconPack`
in it.

A pack holds icon files only, no programs or documents. Tooltypes, default
tools, positions and window sizes are left out, so nothing private goes along.
Your default icons are in it too, as `def_drawer.info` and so on. An icon that is
there many times with the same name and picture is saved once.

The pictures still belong to those who drew them: the icons of AmigaOS, for
example, are not free to pass on. Ask before you publish a pack.

## GlowIcons on a 3.1 system

An icon file has room for two pictures: the GlowIcon, and an old-style one
(planar) for systems that do not know GlowIcons. In many GlowIcons, such as those
of AmigaOS 3.2, the old-style picture is only a dot, and Workbench 3.1 shows that
as a little square.

* **Replace** keeps the icon's old picture when the GlowIcon has only a dot.
* **For 3.1...** gives the GlowIcons on a disk that have only a dot a proper
  old-style picture. It takes the one of an old icon with the same name, from a
  drawer you choose. If there is none, or if you choose **Make it**, it makes one
  in four colours from the GlowIcon.

**Undo** takes back both.

## What changes, and what does not

Only the picture and its size. Position, the drawer's window, tooltypes, default
tool and stack stay as they are, and so do the file's protection bits and
comment.

The old icons are saved in a file `IconSwapGlow.undo1` (then `2`, `3`...) in the disk
or drawer you chose to fix. **Undo** takes back the newest one, also after a
restart. Delete these files when you are happy with the result.

GlowIcons are often larger than the old icons, so some windows need Clean Up and
Snapshot afterwards. A window that is already open shows the new icons after you
close and open it.

OS 4 icons in true colour, and PNG icons, are left alone.

## Requirements

AmigaOS 3.0 or later. To *see* GlowIcons in colour you need an `icon.library` that
knows them (AmigaOS 3.5 or later, 3.1.4, 3.2, or a newer library on 3.1) and
a screen with enough colours. Otherwise Workbench shows the plain picture that is
in the same file.

## Shell

```
IconSwapGlow SYS: FROM=Work:GlowIcons                     show what would change
IconSwapGlow SYS: FROM=Work:GlowIcons DEFAULTS REPLACE    change it
IconSwapGlow SYS: UNDO                                    take the last change back
IconSwapGlow SYS: EXPORT=Work:MyPack                      save its GlowIcons as a pack
IconSwapGlow SYS: PLANAR FROM=Work:OldIcons               old-style pictures for 3.1
```

`DRAWERS` (default), `PROGRAMS`, `DOCUMENTS` and `DISKS` choose the kinds,
`FROM2=` a second collection, `DEFAULTS` the default icon where no name matches,
`NEWICONS` replaces NewIcons too, `QUIET` prints less.

## Translations

IconSwapGlow uses locale.library. See `catalogs/README.txt`.

## Building

`make` builds the Amiga program (Bartman's m68k-amiga-elf-gcc), `make linux-gui`
the same window for Linux (libsdl2-dev), `make test` runs the tests on Linux.

## How it was made

The code was written by an AI, Claude Code from Anthropic. The idea, the
decisions and the testing are John Hertell's.
