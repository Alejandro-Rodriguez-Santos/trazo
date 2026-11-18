---
name: trazo
description: Inspect or render a PDF with the local Trazo annotation editor.
---
Use `trazo check INPUT.pdf --json` to validate an unlocked PDF and count pages.
Use `trazo render INPUT.pdf OUTPUT.png --json` to render its first page.
Use `trazo open INPUT.pdf` to open the editor. Ctrl+S saves embedded annotations
atomically to the original PDF. Do not overwrite unrelated files.
