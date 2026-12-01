Blocksmith 2 texture packs (row 7-12)
=====================================

A texture pack swaps the game's block pictures for your own. A pack is
one PNG picture in a folder of its own on the SD card:

    sdmc:/3ds/blocksmith2/packs/<name>/atlas.png

<name> is the pack's folder name: 1 to 16 letters, digits, '-' or '_'
(no spaces or dots). The game lists up to 8 packs, the first 8 by name.

Easiest start: the template
---------------------------
1. In the game press SELECT for the settings screen.
2. Go down to TEXTURES and press A.
3. Choose MAKE TEMPLATE and press A. The page says TEMPLATE SAVED.
4. Take the SD card out. The game's own picture is now at
       sdmc:/3ds/blocksmith2/packs/template/atlas.png
5. Copy the "template" folder to a new name (for example "mypack"),
   paint over its atlas.png, and put the card back.
6. SELECT, TEXTURES, choose MYPACK, press A. It is used at once.

The picture
-----------
- 256 x 512 pixels (row 9-02), PNG, not interlaced, 8 bits a channel (RGB,
  RGBA, grey, grey with alpha) or a palette of 1, 2, 4 or 8 bits. 16-bit
  and interlaced PNGs are not read: save as 8-bit, "interlace: none".
- A 256 x 256 picture still works: packs made before the picture grew are
  read as the top half (page 1), every tile where it always was. The
  bottom half is then left as the game's own.
- At most 1 MB.
- Two pages of 16 x 16 tiles of 16 x 16 pixels, page 2 under page 1. Tile
  number i is in column i % 16 and row i / 16, counted from the top left
  of the whole picture, so tiles 0 to 255 are page 1 and 256 to 511 page
  2. Page 2 is spare: its tiles are slate-blue squares until the game
  uses them. The template shows which tile is which block.
- A tile left wholly see-through (every pixel's alpha 0) keeps the
  game's own tile, so a pack can change just a few blocks.
- Alpha counts as it does in the game's own picture: water and glass are
  partly see-through, the rest solid.

When a pack can't be used
-------------------------
The game uses its own picture and says why under the list:

    NO ATLAS PNG - BUILT-IN     the folder has no atlas.png
    FILE TOO BIG - BUILT-IN     atlas.png is over 1 MB
    BAD PNG - BUILT-IN          not a PNG, damaged, 16-bit or interlaced
    BAD SIZE - BUILT-IN         not 256 x 512 (or the older 256 x 256)

The pack stays chosen (fix the file and choose it again, A re-reads it).

Kept between plays
------------------
The pack chosen is saved in settings.dat with the other settings, when the
world saves (SAVE, the autosave, or quitting with START). Next time the
game starts it loads that pack. BUILT-IN goes back to the game's own.
