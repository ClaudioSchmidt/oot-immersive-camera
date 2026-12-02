Immersive Camera 0.12.1 for Linux - first and third person camera for Ocarina of Time (Switch 2), game 1.1.1
For a PC port's native Linux build (Hookshot, Triforce, Longshot). Needs HSML 2.1 for Linux: https://gamebanana.com/mods/741559
Tested in WSL with a software renderer (Hookshot v2.3.2, Triforce v0.8.3, Longshot v3.2.0): the mod loads. Not played yet.
It runs from its settings file, oot_immersive_camera.txt in the game folder (the same file and words as on Windows;
written with the defaults at the first start, read again whenever it changes; presets in mods/Immersive Camera/presets/).
With HSML's Mod Menu for Linux (hsml/libhsml-ui.so, in HSML 2.1's Linux zip) its page, the PC keys of its bindings
and the crosshair dot work as on Windows. Without it they do nothing; its log, hsfp.log in the game folder, then
says "settings page: none".

INSTALL
Extract the zip into the port's folder (the one holding bin/): gives mods/Immersive Camera/. Start the game with HSML
(its README: sh hsml/hsml-start.sh). hsml.log lists the mod as "loaded".
Uninstall: delete the mod folder (and oot_immersive_camera*.txt in the game folder).
The optional head patch of the PC zip is not in this zip (its tools are tried on Windows only).

CONTROLS (defaults; change them in oot_immersive_camera.txt)
Hold R3 0.8 s ................... camera mode: first person on / off
Hold R3 + right stick ........... camera distance (all the way in = first person; the mouse wheel too, with the menu)
L3 .............................. sprint

LINKS
Page:   https://gamebanana.com/mods/740689
Source: https://github.com/ClaudioSchmidt/oot-immersive-camera (GPL-2.0, see LICENSE)
