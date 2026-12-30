"""Adapt the local Omarchy version's dock while keeping its IPC endpoint."""
from pathlib import Path
import json, re, shutil, sys

def adapt(folder):
    dock = folder / "DockWindow.qml"
    grid = folder / "AppGrid.qml"
    text = dock.read_text()
    if "Baker keyboard dock" in text:
        return
    if "AppsSlot {}" not in text or "mask: Region {" not in text:
        raise SystemExit("Unknown dock layout. No profile applied.")
    start = text.index("  mask: Region {")
    end = text.index("\n  }",start)+4
    text = text[:start]+"""  // Baker keyboard dock. Super+Space uses the existing apps IPC target.
  mask: Region {}"""+text[end:]
    text = text.replace("      AppsSlot {}\n","")
    text = text.replace("appRepeater.count + 1","Math.max(1, appRepeater.count)")
    text = text.replace("var first = window.slotSize","var first = 0")
    text = text.replace("(externalDragging ? 2 : 1)","(externalDragging ? 1 : 0)")
    text = text.replace("exclusiveZone: 0","exclusiveZone: window.contentShown ? window.slotSize + window.gap : 0",1)
    text = re.sub(r"  // Kept clear of the bar's reserved edge.*\n  // floating windows.*\n","",text)
    content = grid.read_text()
    for handler in ["TapHandler","DragHandler","HoverHandler","WheelHandler"]:
        content = re.sub(r"^( +)"+handler+r" \{$",r"\g<0>\n\1  enabled: false",content,flags=re.M)
    dock.write_text(text)
    grid.write_text(content)

if __name__=="__main__":
    source, dest = map(Path,sys.argv[1:])
    if dest != source:
        shutil.copytree(source,dest)
        path = dest / "manifest.json"
        manifest = json.loads(path.read_text())
        manifest.update(id="baker.dock",name="Baker keyboard dock",omarchy={"clonedFrom":"omarchy.dock"})
        path.write_text(json.dumps(manifest,indent=2)+"\n")
    adapt(dest)
