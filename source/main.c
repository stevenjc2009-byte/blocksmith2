#include <3ds.h>

#include "game.h"

/* Roadmap row 3-06: the endless world, a settings screen, a seed for each new world, saving, a
 * list of the saved worlds, and day and night. With worlds saved the game starts on the world list
 * (worldlist.h), under the title (title.h), the world played last chosen: A (or OPEN) opens the
 * chosen world (its changed chunks, where the player stood and looked, the hotbar), Y (or RENAME)
 * gives it a new name, L (or DELETE) deletes it after asking, and X (or NEW) goes to the new-world
 * screen (newworld.h), which is where the game starts with no worlds saved. It shows the new
 * world's seed, random at first: X (or its button) rolls a new random seed, Y (or its button)
 * opens the 3DS keyboard to type one (a whole number is that seed, words become one, seed.h), A
 * (or PLAY) makes a new world from that seed, in the next free folder on the SD card (save.h), and
 * B (or BACK) goes back to the list. The settings and the world played last are kept too. A
 * new player starts in chunk (0, 0) of the seed's gentle hills, facing north. The ground is made
 * as the player walks (stream.h): the chunks out to the view distance round the player's chunk are
 * drawn (3 at start: 7 x 7), one mesh each, and one more ring round them is kept; one chunk or
 * mesh is made each frame, nearest first, and chunks further away are put away, changed ones saved
 * to the SD card as they go (and loaded from it when they come back). SELECT opens and closes the
 * settings screen on the bottom screen (settings.h, row 7-02): view distance, music and sound
 * volumes, the frame counter, look speed, invert look and a page of the controls; while it is open the player stands still and R, L, SAVE
 * and the hotbar do nothing, but the world goes on being made and drawn, so a new view distance
 * shows at once. The Circle Pad walks, by where the camera faces; gravity holds the player on the
 * ground, blocks stop them, and walking into a one-block step hops up it (no jump button). A B X Y
 * look around, and so does the C-stick on a New 3DS (an Old 3DS has none). D-pad Down turns
 * sneaking on and off (row 5-11, sneak.h): slower, the eye lower, never off an edge. A crosshair
 * marks the middle of the top screen; R breaks the block under it, up to 5 blocks away, at once
 * (timed mining comes with tools, kickoff P-4), throwing its bits, and L puts the chosen block
 * against the face looked at, never inside the player; the chosen block shows in the bottom right
 * and swings with R and L (hand.c, row 3-05). The meshes of the chunks a change touches are
 * rebuilt. The bottom screen is grass green with nine block slots along its foot (grass, dirt,
 * stone, then empty); tapping a slot chooses it. BAG, left of SAVE, opens the bag (bag.h, row
 * 5-02): 27 more slots above the hotbar, and two taps swap any two slots' blocks. In a creative
 * world it reads BLOCKS and opens the block picker instead (picker.h, row 5-03): a tap puts a
 * block in the chosen slot. In a survival world CRAFT, left of BAG, opens a 3 by 3 crafting grid
 * (craft.h, row 5-06). MAP, left of CRAFT, opens the live map of where the player has been (maptab.h, row 7-04). SAVE in its top-right corner saves the world (saveui.h), and so does an
 * autosave every 3 minutes, closing the lid and HOME (lidsave.h); a message says how it went,
 * after the lid or HOME once the game is back. The game shows a new picture every second screen
 * refresh, 30 a second, and a counter in the bottom screen's top-left corner shows the frames a
 * second (SHOW FPS in the settings turns it off). START saves and quits; on the start screens
 * it just quits. A day and night takes 20 minutes (sky.h): the sun rises in the east and sets in
 * the west, the sky glows orange round both, the moon crosses the night sky and the world grows
 * dim; the time of day is saved with the world. Every 10 to 25 minutes it rains for 3 to 6
 * minutes, snow in cold places, the sky grey and the world darker (weather.h); the weather is
 * saved too. The chunk meshes are in meshes.c, the start screens' loop in start.c, frame pacing
 * and the crosshair in frame.c, the Circle Pad and look keys read in controls.c, the sky drawn in
 * skydraw.c. Water let out (a bank broken) runs downhill and spreads, a cell every quarter second
 * (row 4-04, water_flow.h). A survival world has 10 hearts and 10 food on the bottom screen (row
 * 5-04, survival.h): falls of more than 3 blocks hurt, food runs down and heals, L eats an apple
 * (oak leaves R breaks may drop one), and at 0 health the death screen shows (deathui.h): RESPAWN
 * at the spawn, or GAME OVER in a ONE CHANCE world (survive.c). L on water with a boat in the hand
 * puts it there, and a minecart goes on a rail; L on one gets in, the Circle Pad drives it and
 * D-pad Down gets out; R hits one, three hits breaking it (row 6-06c, survive_ride.h). D-pad
 * Up goes round first person, behind and in front (row 7-08, camview.h); the top screen is drawn
 * in view.c. The game itself is in game.c (made once, then each game) and
 * game_loop.c (its frames). JOIN on the start screens joins a server (row
 * 9-15, joinscreen.h, game_net.h): its world, nothing saved; START leaves
 * it, and a game on a server that ends goes back to the start screens. */

static Game s_game;

int main(void)
{
    GameEnd end;

    if (!game_boot(&s_game))
        return 1;
    do
        end = game_play(&s_game);
    while (end == GAME_TITLE);
    game_exit();
    return end == GAME_FAIL ? 1 : 0;
}
