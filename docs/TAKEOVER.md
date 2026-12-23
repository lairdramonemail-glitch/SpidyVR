# Symbiote takeover (the player's design, December 23)

Not built yet.

- In: symbiote suit, one arm (either) pointed at a locked-on enemy, X and Y together. Out: X and Y again (also when he is knocked out).
- Seen from his head, his head gone; Spider-Man stands idle where he was left, with his head.
- Full control by motion: look, walk, turn, both arms.
- Off: webs of every kind, mask gesture, gadget wheel, perch, every other Spider-Man power.
- Combat: fists first. Lock on and lunge within 5 m; the lunge is sometimes a kick.
- Guns: picked up by hand and fired. Down at the waist it reloads. Magazine by weapon.
- Guns are solid: they pass through neither the player, others nor the world.

Notes
- Arms: as the mirror's (game_grab.cpp, "The mirror's arms": limbs::Hold). Walking: steer(). View: rig.update()'s feet.
- Guns are actors of the game's own (actors/wpn_gun_pistol_master, actors/wpn_gun_assault_rifle ...). A shot can be a ray and native_bodies::damage; the bots' own firing (BotWeaponManager, BotStateFireWeapon) is not needed.
- Solid: solid_hand.hpp, with the gun's length.
- Open: his body's facing; every path by which the hands drive Spider-Man has to be shut meanwhile; the sound and flash of a shot.
