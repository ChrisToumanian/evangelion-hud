# NORAD@home skins

Choose **Settings → General → Skin** in version 1.12.0 or later. Default and Evangelion are built in.

[**Evangelion**](Evangelion.json) is the editable example inspired by *Neon Genesis Evangelion*. The preview uses simulated readings in the normal desktop widget.

![Evangelion desktop widget](../docs/skins.gif)

In the ZIP, `Skins\Evangelion.json` overrides the built-in Evangelion design for both the widget and Windows screen saver. Restart both to reload changes. Remove the file to restore the built-in design.

## Start a new skin

1. Save [Evangelion.json](Evangelion.json) under a new filename in a `Skins` folder next to your executable.
2. Change the `name` inside the file. The name must be unique.
3. Edit a block, quit the app and launch it again. Choose the new name in **Settings → General → Skin**.

Try moving the flight grid's `TRACK` compass or changing the Moon's rise and set markers. [The authoring guide](../SKINS.md) covers layouts, fields, artwork, animation and file limits.
