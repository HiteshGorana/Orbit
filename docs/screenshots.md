# Screenshot capture

[← Orbit](../README.md) · [All guides](../README.md#documentation) · [Shortcuts](../SHORTCUTS.md)

On macOS 14 or later, press **⇧⌘X** or choose **Capture Screenshot** above **Shortcuts** in the Orbit menu. An existing binding for that combination takes precedence. Orbit requests Screen Recording access when you first try to capture a screenshot. Complete the macOS prompt before selecting a region. If the editor doesn’t open after you grant access, press **⇧⌘X** again. If needed, enable the app you’re using (Orbit, Orbit Dev or Orbit Local) under **System Settings → Privacy & Security → Screen & System Audio Recording** and reopen it.

Drag a region on any one display. The badge shows the output size in pixels. Drag a handle to resize the region, or drag inside it with no drawing tool active to reposition the crop. Starting a new selection outside the region clears its annotations.

If the badge shows **Copy failed**, the editor stays open so you can retry. If Orbit cannot measure a text edit, the draft stays open and the original label keeps its size. Retry with **Return** before copying. If a text label, marker number or measurement cannot be rendered, ordinary and scrolling captures stop before replacing the clipboard or saving an incomplete image.

## Drawing tools

- Drag the grip to move the frosted toolbar. It follows Light and Dark Mode. Hover over a button to see its name and available shortcut. Press the active tool’s shortcut again to turn it off.
- Choose **Shapes** for a rectangle (**R**), ellipse (**O**), triangle (**G**), diamond (**D**), line (**L**), speech bubble (**B**) or star (**S**). Other shortcuts are **P** for pencil, **A** for arrow, **H** for highlighter, **T** for text, **X** for privacy, **N** for numbers and **C** for color and stroke. These shortcuts pause while you type a label.
- Click **Eraser** or press **E**. Adjust **Size** and choose **Object** to remove a whole annotation or **Stroke** to erase parts of arrows, shapes, Pencil and Highlighter strokes, measurements, labels and markers. Privacy regions can only be erased as whole objects. Hover to highlight a target. A click affects the topmost eligible mark. Drag to erase across marks and press **⌘Z** to undo the entire drag. Locked marks are skipped. Erasing a privacy region reveals the original screenshot underneath.
- Click **Pencil** or press **P** to choose Freehand, Brush, Dashed, Dotted or Measure pixels. Orbit remembers the mode across captures until you quit. Drag a stroke to move it, drag a handle to resize it or **Option**-drag to rotate it. Reopen Pencil to restyle a selected stroke. For an editable ellipse or rectangle, hold **Command** when releasing a closed Freehand stroke.
- **Measure pixels** shows the distance between endpoints in the exported image, rounded to the nearest pixel. Drag either endpoint to adjust the measurement. Hold **Shift** to snap to 45° increments.
- Click **Arrow** or press **A** to choose a filled, open, double-headed, dashed, curved or elbow arrow. Drag to draw. Move an arrow by dragging its body, drag either endpoint to change direction or length, or use the middle handle to bend a curved arrow. Hold **Shift** to snap to 45° increments. Reopen **Arrow** with an arrow selected to change its style. Orbit remembers the last choice across captures until you quit.

## Cropping and scrolling capture

- Click **Crop** to show thirds guides. Drag the edges or corners to resize, or drag inside to move. Choose **Free**, a preset ratio or **Original** for the starting proportions. **Reset** restores the starting bounds. **Return** applies the crop and **Esc** cancels. Switching tools applies the crop. Undo and redo restore the bounds while keeping annotations outside the crop.
- For a long page, select just the scrolling content and click **Scrolling capture** beside Crop. Scroll slowly inside the crop with a mouse or trackpad. The first live frame starts the capture. The first clear match sets the direction. If the arrow turns amber, scroll back slowly until the dimensions reappear. Keep scrolling that way and watch the width grow for sideways scrolling or the height for vertical scrolling. **✓** or **Return** copies the stitched PNG once the dimensions have grown. If no frames matched, the editor shows **No overlap** and leaves the clipboard unchanged. **×** or **Esc** returns to the original crop. During scrolling, Orbit temporarily reserves Return and Esc across apps. If another shortcut owns either key, use the controller buttons.
- Drag across the crop to draw the selected shape. Click its outline to select it for editing. Use the highlighter to emphasize details.

## Privacy and visual effects

- Click the checkerboard to choose **Pixelate**, **Blur** or **Redact** from left to right. Drag a rectangle to preview the effect. Click a region to move or resize it, then reopen the checkerboard to change its effect. Pixelate and Blur remember separate strength settings.
- Use **Redact** for sensitive information. It replaces covered pixels with opaque black in the exported PNG, even where other marks overlap. Pixelate and Blur can leave details recognizable. In scrolling captures, annotations cover only the initial viewport.
- Click **Spotlight** to dim the rest of the crop around one or more rectangular or circular windows. Drag to draw, move or resize a window, and use **Dim** to adjust the shared backdrop opacity.
- Click **Magnifier** to place or drag a circular zoom lens. Adjust magnification (1×–8×) or lens **Size** from the toolbar, or drag its lower-right grip to resize. Privacy and redaction marks are applied before enlargement.

## Numbers and text

- Press **N** or click **Number** to choose a filled circle, outlined circle, rounded square or plain number. Pick **S**, **M** or **L** and click in the crop to place each successive marker. The color swatch controls color and opacity. Filled markers choose light or dark text automatically.
- The number field sets the next number (1–999999). The reset button starts a new sequence at 1. Double-click a marker to edit its number. Press **Return** to apply or **Esc** to cancel. Edits and deletions renumber following markers up to the next manually numbered marker or new sequence.
- Drag a marker to move it or drag its lower-right handle to resize it. To change a selected marker’s style or size, reopen **Number** from the toolbar. Orbit remembers these choices across captures until you quit.
- Choose **Text** (Aa) and click inside the crop to type inline. Press **Shift+Return** for a new line or drag the bottom-right handle to resize. The default font is [Excalifont](https://plus.excalidraw.com/excalifont). You can also choose Patrick Hand or Bradley Hand. Orbit bundles [Excalifont](../resources/Excalifont-OFL.txt) and [Patrick Hand](../resources/PatrickHand-OFL.txt) under the SIL Open Font License 1.1. The row above Aa sets the font, size, bold and italic. Open **…** for character spacing or to reset formatting. Press **Return** or click an empty spot inside the crop to finish. Click again to start another label. Double-click a label to edit it.
- Drag a label’s corner to resize it proportionally. Hold **Option** and drag the label or a corner to rotate it.

## Selection, layers and export

- Click the cursor beside the grip or press **V** for **Selection**. Click a mark to show its controls. Drag the mark to move it or drag a corner to resize it. Drag the circular arrow above a shape, label or stroke to rotate it freely. Click empty space to deselect.
- Use the floating toolbar to change style, duplicate, rotate 90° clockwise, reorder, lock or delete the mark. Locked marks remain selectable so you can unlock them. **Delete** also removes an unlocked selection.
- Open **Layers** to bring a mark to the front, move it forward or backward one layer, or send it to the back. Layer changes preserve marker numbering. Opaque redactions always render last.
- Click the color swatch to choose from eight colors, adjust opacity or pick one of three stroke widths for lines and shapes. The highlighter starts yellow at 35% opacity. Pixelation stays opaque.
- Style changes appear immediately on the selected mark. Orbit remembers each tool’s settings across captures until you quit. One undo reverses an entire opacity drag.
- Hold **Shift** while drawing or dragging a corner to give a closed shape equal width and height or to snap a line or arrow to 45° increments, including horizontal and vertical. Hold **Shift** while drawing with the pencil or highlighter to make a straight line at the same angles.
- Press **⌘Z** to undo an annotation edit and **⇧⌘Z** to redo it. Click the **Copy** icon (two overlapping pages) or press **⌘C** to copy the selection as a PNG and close the editor. **Esc** or **×** cancels. Orbit copies screenshots to the clipboard without saving a separate file.

## Verification

Run `make capture-test` in a graphical session for the sanitized editor tests. They use synthetic 1× and 2× images and a private pasteboard. To check live capture, repeat the selection on each display, paste into Preview using **File → New from Clipboard**, and compare the image dimensions with the badge. Confirm the toolbar and selection handles are absent.
