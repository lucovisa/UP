# UP interface mods

Portable UP for Linux loads interface mods from `data/mods/` at startup. Each mod has its own folder and one file called `mod.json`. You can install, edit and remove mods while UP is open.

## Install a mod

1. Open the folder that contains `UP.desktop`.
2. Open `data`, then `mods`. Create `mods` if it is missing.
3. Extract the mod there. For a mod called Ocean, the file should be at `data/mods/ocean/mod.json`.
4. Open **Settings > Mods**. New mods are enabled automatically. Use the switch next to the name to turn a mod off or back on.

UP remembers your choice by folder name. To uninstall Ocean, delete the `ocean` folder. If a change does not appear, click **Reload mods**.

## Make your first mod

Copy the [ocean folder](../examples/ocean/) from the repository into `data/mods/`. You can also create `data/mods/ocean/mod.json` yourself and save the following as UTF-8 plain text.

```json
{
  "schema": 1,
  "name": "Ocean",
  "version": "1.0",
  "priority": 10,
  "ui": {
    "accentDark": "#25819A",
    "accentLight": "#09677D",
    "titleSize": 26,
    "serverSize": 16,
    "rowHeight": 60,
    "flagSize": 26
  },
  "labels": {
    "en": {
      "servers": "My connections",
      "search": "Find a server"
    }
  }
}
```

Open the server list. The heading should be larger and the accent color should be teal. With English selected, the heading reads **My connections**. Change `titleSize` to `30` and save the file to see the heading grow.

For a smaller mod, keep `schema`, `name` and just the options you want. For example, this file changes only the heading size.

```json
{
  "schema": 1,
  "name": "Large heading",
  "ui": { "titleSize": 26 }
}
```

## File format

Use a folder name of 1 to 48 characters. Start with a lowercase English letter or digit. The remaining characters can also include `-` and `_`. Use a unique name so your mod keeps its own switch.

| Field | Accepted values |
| --- | --- |
| `schema` | Required. Use the number `1` |
| `name` | Required. Display name, up to 60 characters |
| `version` | Optional text, up to 24 characters |
| `priority` | Integer from 0 to 100. Defaults to 0 |
| `ui.accentDark` | Dark theme accent in `#RRGGBB` format |
| `ui.accentLight` | Light theme accent in `#RRGGBB` format |
| `ui.titleSize` | Server list heading, 18 to 32 px |
| `ui.serverSize` | Server name, 12 to 19 px |
| `ui.rowHeight` | Server row, 54 to 88 px. Compact mode keeps its own row height |
| `ui.flagSize` | Server flag or globe, 16 to 32 px |

Use whole numbers for sizes. Include at least one setting in `ui` or `labels`. Fields such as `ui.titleSize` in the table belong inside the `ui` object, as shown above.

### Change labels

Under `labels`, use the language code from the filename in `data/languages/`. For example, `en.json` uses `en`. The built-in codes are `en`, `de`, `es`, `fr` and `ru`. Add one object per language. Other languages keep their own text.

| Key | Where it appears |
| --- | --- |
| `servers` | Server list heading |
| `search` | Search box placeholder |
| `nothing` | Empty search results |
| `localProfiles` | Locally added server group |

Use plain text up to 80 characters per label. Avoid angle brackets, line breaks and control characters. To add a complete translation, copy `data/languages/en.json` to a new file such as `en-custom.json`, edit its `name` and translated values, restart UP and select it under **Settings > Language**.

### Combine mods

UP applies enabled mods in order of increasing priority. At the same priority, folder names are sorted alphabetically. The last mod to set a particular field wins. For example, a second mod with priority 20 can override Ocean's heading size while keeping its colors and labels.

## Troubleshooting

- **Missing mod**. Check for an extra folder after extraction. UP reads `ocean/mod.json` directly inside `data/mods/`. It skips hidden folders, archives and loose files.
- **Invalid mod**. Check the commas, quotes and field names. Unknown fields, invalid values or malformed JSON cause UP to skip the entire mod. Fix the file and save it again.
- **File error**. Keep `mod.json` at or below 64 KiB. Use ordinary files and folders owned by your account. Avoid symbolic links, hard links and permissions that allow everyone to write.
- **Too many folders**. Keep at most 64 visible mod folders. Above this limit UP pauses all mods until you remove the extra folders.
- **Updates do not appear**. Use **Settings > Mods > Reload mods** if your filesystem does not report changes.

## Share a mod

Zip the mod folder with `mod.json` directly inside it. Share only that folder. Keep your settings, subscription links and credentials private.

For a mod included in a Linux build, commit `mods/ocean/mod.json` in the repository. GitHub Actions copies it to `UP/data/mods/ocean/mod.json` and leaves this README out of the portable ZIP.

The loader only applies the interface fields listed here. It does not run scripts, load QML plugins, apply patches or download mods. Android builds do not load these folders.
