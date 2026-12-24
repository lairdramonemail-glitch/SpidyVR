# Symbiote takeover (the player's design, December 23)

Step 1 is built (ride.hpp, December 23): in and out, his eyes, walk and arms, the others after him, his death, and his flight when left alive. Fists, lunge and guns are not.

- In: symbiote suit, one arm (either) pointed at a locked-on enemy, X and Y together. Out: X and Y again (also when he is knocked out).
- Seen from his head, his head gone; Spider-Man stands idle where he was left, with his head.
- Full control by motion: look, walk, turn, both arms.
- The others go on attacking Spider-Man until the player strikes one of them in his new body; from then on they are on that body, and on Spider-Man again once he is back. Spider-Man, left alone, stands idle until he is attacked; only then does the symbiote fight with him, the way Tobey and Andrew do (the same mind and moves), and X and A calls its finisher. It can die, no regeneration: back in Spider-Man, with the dodge's own sound. Left alive, he is scared and runs.
- Off: webs of every kind, mask gesture, gadget wheel, perch, every other Spider-Man power.
- Combat: fists first. Lock on and lunge within 5 m; the lunge is sometimes a kick.
- Guns: picked up by hand and fired. Down at the waist it reloads. Magazine by weapon.
- Reload: a sound (the game's own if it has one, else a clip of the player's) and a display: rounds left by the gun, low, empty, reloading; in the chosen UI style.
- Guns are solid: they pass through neither the player, others nor the world.

Notes
- Arms: as the mirror's (game_grab.cpp, "The mirror's arms": limbs::Hold). Walking: steer(). View: rig.update()'s feet.
- Guns are actors of the game's own (actors/wpn_gun_pistol_master, actors/wpn_gun_assault_rifle ...). The trigger fires it as the enemies already do (the player: "enemies can already shoot, so give me that option"): the body's own weapon (BotWeaponManager, BotStateFireWeapon), for its sound, flash and bullet, pointed where the hand points. Only if that cannot be aimed by hand: a ray and native_bodies::damage.
- Solid: solid_hand.hpp, with the gun's length.
- Open: his body's facing; every path by which the hands drive Spider-Man has to be shut meanwhile; firing the bot's weapon on demand, along the hand.

## Built on December 23 (steps 2 and 3)
- The one before him (5 m, a direct look at him) is marked; X by itself locks on and off. A fast punch out of reach
  takes the body to him (`guns::Lunge`), one in three ends as a kick; each makes him hostile.
- Guns (`guns.hpp`): the body's own in the right hand, or one that lies about, taken with a grip and let go with it. The
  trigger fires, the waist reloads. The game's own WeaponFiredEvent goes to the gun for its bang and flash; the bullet is
  a ray here and `native_bodies::damage`. Hands and guns are held out of walls and people (`Seen::push`).
- His feet step (`guns::Gait`) through the limbs' `feet`.
- The black suit's alarm: the first enemies on him turn every fight about on him (`stepAlarm`); none are made for it.
