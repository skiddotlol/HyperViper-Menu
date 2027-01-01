#include "about.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <cstdio>
#include <string_view>
#include <unordered_map>

#include "menu_state.hpp"
#include "mods.hpp"
#include "visual.hpp"

namespace {
struct Text { char const *what, *how = nullptr; };

constexpr char const* kSpam = "Hold right grip to keep playing it. Only you hear it.";
constexpr char const* kNote = "Press it once for each note. Only you hear it.";
constexpr char const* kWrist = "Switch it on, then look just above your right wrist.";
constexpr char const* kStick = "Switch it on, then push either stick to turn. Let go to keep that angle.";
constexpr char const* kBuild = "Look where you want it and press this. Build Color changes the color.";
constexpr char const* kSpot = "Stand where you want to come back to and press it.";

std::unordered_map<std::string_view, Text> const& texts() {
    static std::unordered_map<std::string_view, Text> const all{
        {"Fly [A]", {"Flies the way you look.", "Hold A to fly and let go to stop. Fly Speed sets how fast."}},
        {"Trigger Fly [RT]", {"Flies the way you look.", "Hold right trigger to fly. Fly Speed sets how fast."}},
#ifdef HV_STEAM
        {"Keyboard Fly [W A S D]", {"Flies with the keyboard, and holds you still in the air when you let go.", "W A S D to fly, Space for up, Ctrl for down. Hold Shift to go faster."}},
#endif
        {"Joystick Fly [LS]", {"Flies with the stick, in the direction you look.", "Push left stick forward, back or to a side. Look up or down to climb or dive."}},
        {"Hand Fly [RG]", {"Flies where your right hand points.", "Point your right hand and hold right grip."}},
        {"Superman [Both Grips]", {"Flies towards your outstretched hands, faster than normal fly.", "Reach both hands where you want to go and hold both grips."}},
        {"Slingshot Fly [A]", {"Speeds up the way you look, and you keep that speed when you let go.", "Hold A to speed up. Let go to glide on."}},
        {"Iron Man [X / A]", {"Each hand is a thruster that pushes you away from its palm.", "Hold X for the left hand and A for the right. Turn your palms down to go up."}},
        {"Jetpack [LT]", {"Pushes you upwards like a jetpack.", "Squeeze left trigger. The harder you squeeze, the stronger it is."}},
        {"Bird Fly [Flap]", {"Flap your arms to fly.", "Swing both arms down fast. Every flap lifts you and moves you forward."}},
        {"Up and Down [LT / RT]", {"Moves you straight up or down.", "Hold right trigger to go up and left trigger to go down."}},
        {"Hover [Hold B]", {"Stops you in mid air.", "Hold B to stay where you are. Let go to fall."}},
        {"Velocity Fly [A]", {"Speeds up very quickly the way you look.", "Hold A. Tap it for short bursts, because you keep the speed."}},
        {"Right & Left Fly [RT / LT]", {"Moves you sideways.", "Hold right trigger to go right and left trigger to go left."}},
        {"Forward & Backward Fly [RT / LT]", {"Moves you forward or back along where you look.", "Hold right trigger to go forward and left trigger to go back."}},
        {"Fly Towards Gun [RG + RT]", {"Flies to the spot you aim at.", "Hold right grip to aim, then hold right trigger to fly there."}},
        {"Noclip Fly [A]", {"Flies the way you look, through walls and floors.", "Hold A. Don't let go inside a wall."}},
        {"Dash Fly [A]", {"Moves you the way you look at one steady speed, and you keep it when you let go.", "Hold A to move."}},
        {"Bark Fly [Sticks]", {"Flies with both sticks and floats when you let go.", "Left stick moves you around. Right stick takes you up and down."}},
        {"Slingshot Bark Fly [Sticks]", {"Like Bark Fly, but you fall when you let go of the sticks.", "Left stick moves you around. Right stick takes you up and down."}},
        {"Zero Gravity Slingshot Fly [A]", {"Speeds up the way you look, without gravity pulling you down.", "Hold A to speed up. Gravity is back when you let go."}},
        {"Fly Speed", {"How fast the fly mods, dashes and drive mods move you."}},

        {"Bot Status", {"Shows if your bot is there. The bot is your own second account in the Steam version of the game, with HyperViper on it.", "It updates by itself. Press it to look again."}},
        {"Type Bot Code", {"Pairs you with your bot, so it only listens to you. You do this once.", "Type the 4 letters from Bot Link in HyperViper Steam Launcher, then press Enter."}},
        {"Stop Bot", {"The bot stops and stands still."}},
        {"Call Bot", {"The bot comes to the lobby you're in.", "Press it in your private or modded lobby."}},
        {"Gorilla Human [LS + A]", {"The bot hides inside your body and its arms are your legs. With body tracking your back bends and twists, and your feet stay.", "Push left stick to walk and press A to jump. The bot has to be in your lobby."}},
        {"Ride Bot [LS + A]", {"You ride on the bot's back.", "Push left stick to ride and press A to jump. The bot has to be in your lobby."}},
        {"Drive Bot [LS + A]", {"You drive the bot around.", "Push left stick where you want it to go, seen from where you look. A makes it jump."}},
        {"Follow Me", {"The bot runs after you and climbs over things."}},
        {"Copy Me", {"The bot stands next to you and does what you do. With body tracking it bends and twists its body like you."}},
        {"Mirror Me", {"The bot stands in front of you and moves like your mirror image. With body tracking it bends and twists its body like you."}},
        {"Bot Dance", {"The bot dances where it is."}},
        {"Record Bot Race", {"Records your run, so the bot can race you with it.", "Switch it on, run up to 3 minutes, then switch it off."}},
        {"Bot Race", {"The bot runs the way you recorded with Record Bot Race.", "Go to the start, switch it on and race it."}},
        {"Forget Bot Code", {"Unpairs you from the bot. It stops listening to you until you type a code again."}},

        {"Speed Boost", {"You jump faster and further when you push off.", "Switch it on and play normally. Boost Strength sets how much."}},
        {"Grip Speed Boost [RG]", {"Speed Boost only when you want it.", "Hold right grip while you push off. Boost Strength sets how much."}},
        {"Boost Strength", {"How strong Speed Boost and Grip Speed Boost are."}},
        {"Uncap Max Velocity", {"Removes the game's top speed, so harder pushes make you faster.", "Switch it on and swing your arms harder."}},
        {"Always Max Velocity", {"Every push sends you off at the top speed, even a small one.", "Switch it on and push off anything."}},
        {"PBBV Walk", {"Pushing off doesn't launch you any more, so you walk instead of jump.", "Switch it on and walk with your hands on the ground."}},
        {"Funny Movement", {"You keep getting faster while you move.", "Switch it on and start moving. Brake or a wall stops you."}},
        {"Dynamic Strafe", {"Slowly turns your jump towards where you look.", "Jump, then look where you want to go."}},
        {"Dash [A]", {"A quick burst forward.", "Press A. You go the way you look, at Fly Speed."}},
        {"Dash Back [X]", {"A quick burst backwards.", "Press X. You go away from where you look."}},
        {"Dash Up [B]", {"A quick burst upwards, also in mid air.", "Press B."}},
        {"Super Launch", {"Shoots you high into the air once."}},
        {"Auto Run", {"Runs the way you look without moving your arms.", "Switch it on and look where you want to go."}},
        {"Drive [LS]", {"Drives you around like a car.", "Push left stick where you want to go. Fly Speed sets how fast."}},
        {"Strafe", {"All your speed goes where you look, so you can turn sharply in mid air.", "Jump and turn your head."}},
        {"Bunny Hop", {"You hop every time a hand touches something.", "Switch it on and touch the ground."}},
        {"Bouncy Hands", {"You bounce back up when you land on your hands, almost as high as you fell.", "Fall onto something with your hands."}},
        {"Brake [LG]", {"Slows you down quickly, also in mid air.", "Hold left grip."}},
        {"Reverse [X]", {"Turns your speed around, so you fly back where you came from.", "Press X while you are moving."}},
        {"Speed Limit", {"You can't go faster than 8 metres per second."}},
        {"Slow Motion", {"Everything runs at half speed for you."}},
        {"Fast Motion", {"Everything runs one and a half times as fast for you."}},
        {"Cinematic Slow Motion", {"Everything runs at a quarter of the speed for you."}},
        {"Cinematic Fast Motion", {"Everything runs a little faster for you."}},
        {"Launch Burst [Both Triggers]", {"One big launch forward and up.", "Look where you want to go and pull both triggers together."}},
        {"Cruise Assist", {"You don't lose speed while you are in the air."}},
        {"Side Glide [LS]", {"Pushes you to the side, also in mid air.", "Push left stick to the left or right."}},
        {"Hop Assist", {"A little extra height each time you jump."}},
        {"Soft Bounce", {"A small bounce when you land on your hands."}},
        {"Anchor Movement [LG]", {"Holds you completely still, also in mid air.", "Hold left grip. Let go to move again."}},
        {"Pull Mod [Grips]", {"Moves you a bit further each time a hand pushes off.", "Hold the grip of the hand you push off with. Pull Mod Power sets how far."}},
        {"Pull Mod Power", {"How far Pull Mod moves you with each push."}},
        {"Dash Left [A]", {"A quick burst to the left.", "Press A. With Dash Right on too, they cancel out."}},
        {"Dash Right [A]", {"A quick burst to the right.", "Press A. With Dash Left on too, they cancel out."}},
        {"Noclip Dash [A]", {"Speeds you up through walls and floors.", "Look where you want to go and hold A. Don't let go inside a wall."}},
        {"Sticky Drive [LS]", {"Drives along the ground and stays on it, also up and down hills.", "Push left stick. Walls stop you."}},
        {"Long Jump [A]", {"Makes a jump carry you further.", "Jump, then hold A in the air."}},
        {"Ground Helper [RG]", {"Stops you from going up, so you stay low.", "Hold right grip while you run."}},
        {"Timer", {"Changes how fast everything runs for you.", "Pick a speed in Timer Speed, then switch this on."}},
        {"Timer Speed", {"The speed that Timer uses. 1x is normal."}},
        {"Freeze Movement", {"You can't move at all until you switch it off."}},

        {"Ghost [A]", {"Your monkey stays where it is while you walk away from it.", "Press A to leave your monkey behind and A again to get it back."}},
        {"Invisible [B]", {"Hides your monkey.", "Press B to disappear and B again to come back."}},
        {"Reset Rig", {"Puts your monkey back to normal and switches off everything in the Rig tab."}},
        {"Rig Gun [RG + RT]", {"Puts your monkey where you aim. You stay where you are.", "Hold right grip to aim, then hold right trigger to put it there."}},
        {"Grab Rig [RG]", {"Holds your monkey in your right hand.", "Hold right grip and move your hand."}},
        {"Rig Physics [RT]", {"Throws your monkey. It falls, rolls and bounces.", "Swing yourself and hold right trigger. Let go to get it back."}},
        {"Floating Rig", {"Your monkey floats up and down above you."}},
        {"Draw Line [RG]", {"Your monkey slides forward and back very fast, so it looks like a line.", "Hold right grip."}},
        {"Draw Circle [RG]", {"Your monkey flies in a circle around you.", "Hold right grip."}},
        {"Spin Head X", {"Your head rolls forward over and over."}},
        {"Spin Head Y", {"Your head spins round like a top."}},
        {"Spin Head Z", {"Your head spins sideways like a wheel."}},
        {"Spaz Head Rotation", {"Your head turns in random directions all the time."}},
        {"Spaz Head X", {"Your head nods at random."}},
        {"Spaz Head Y", {"Your head turns left and right at random."}},
        {"Spaz Head Z", {"Your head tilts at random."}},
        {"Spaz Head Position", {"Your head and body shake, but your hands don't."}},
        {"Random Spaz Head Rotation", {"Your head goes wild for a moment, every few seconds."}},
        {"Random Spaz Head Position", {"Your head and body shake for a moment, every few seconds."}},
        {"Decapitate Rig", {"Your head hangs off as if your neck were cut."}},
        {"Upside Down Head", {"Your head is upside down."}},
        {"Backwards Head", {"Your head faces backwards."}},
        {"Sideways Head", {"Your head faces sideways."}},
        {"Broken Neck", {"Your head is tipped over onto one side."}},
        {"Head Bang", {"Your head bangs to a beat."}},
        {"Lay Down", {"Your monkey lies on its front."}},
        {"Flat On Back", {"Your monkey lies on its back."}},
        {"Sideways", {"Your monkey lies on its side."}},
        {"Tilt Left", {"Your monkey leans to the left."}},
        {"Tilt Right", {"Your monkey leans to the right."}},
        {"Lean Forward", {"Your monkey leans forward."}},
        {"Lean Back", {"Your monkey leans back."}},
        {"Butt Head", {"Flips your monkey over, so its bottom is where its head was."}},
        {"Spider Crawl", {"Your monkey crawls low on its belly with its head up."}},
        {"Backwards Rig", {"Your monkey faces the other way."}},
        {"Upside Down Rig Full", {"Turns your monkey upside down around its head."}},
        {"Upside Down Rig", {"Turns your monkey upside down, at the same height as before."}},
        {"Forwards Rig", {"Your monkey is tipped back until it is nearly flat."}},
        {"Crawling Rig", {"Your monkey is tipped forward until it is nearly flat, as if crawling."}},
        {"Spaz Rig Full", {"Your whole monkey turns in random directions all the time."}},
        {"Spin Body Y", {"Your monkey spins round like a top."}},
        {"Spin Body Z", {"Your monkey does cartwheels."}},
        {"Spin Body X", {"Your monkey does flips over and over."}},
        {"Spin Body Forwards", {"Your monkey spins while tipped back."}},
        {"Spin Body Crawling", {"Your monkey spins while lying on its front."}},
        {"Upside Down Spin Bot", {"Your monkey spins upside down."}},
        {"Spin Bot", {"Your monkey spins round very fast."}},
        {"Control Rig Rotation [Sticks]", {"You turn your monkey any way you like.", kStick}},
        {"Flip [A / B]", {"Your monkey does one flip.", "Press A for one way and B for the other."}},
        {"Spin Rig Body", {"Only your torso spins. Your head and hands stay where they are."}},
        {"Spaz Rig Body", {"Only your torso turns in random directions."}},
        {"Reverse Rig Body", {"Only your torso faces backwards."}},
        {"Upside Down Body", {"Only your torso is upside down, tipped over sideways."}},
        {"Forwards Body", {"Only your torso is tipped back until it is nearly flat."}},
        {"Crawling Body", {"Only your torso is tipped forward, as if crawling."}},
        {"Upwards Body", {"Only your torso points upwards, flipped over backwards."}},
        {"Bellydance Body", {"Your torso wiggles as if you were dancing."}},
        {"Static Body Tracking", {"Your torso turns and tilts exactly like your head."}},
        {"Control Body Rotation [Sticks]", {"You turn only your torso any way you like.", kStick}},
        {"Rec Room Body", {"Your torso follows your head slowly, as in Rec Room."}},
        {"Semi Full Body", {"Your torso turns towards your head and hands, a bit like body tracking."}},
        {"Freeze Body Rotation [RG]", {"Your torso keeps facing the same way.", "Hold right grip and look around."}},
        {"Spaz Rig [A]", {"Your body and hands shake.", "Hold A."}},
        {"Spaz Rig Hands [A]", {"Your hands fly around in random directions.", "Hold A."}},
        {"Paralyze Rig", {"Your arms are folded away, so they don't move."}},
        {"Ragdoll Rig", {"Your monkey lies limp on the floor."}},
        {"Chicken Rig", {"Your arms cross in front of you like little chicken wings."}},
        {"Amputate Rig", {"Your arms are folded away and your head hangs off."}},
        {"Auto Dance [A]", {"Your monkey dances by itself.", "Hold A."}},
        {"Auto Griddy [A]", {"Your monkey does the Griddy and walks away from you.", "Hold A. Let go to get your monkey back."}},
        {"T Pose [A]", {"Your monkey holds its arms straight out.", "Hold A."}},
        {"Helicopter [A]", {"Your monkey spins with its arms out and takes off.", "Hold A. Let go to get your monkey back."}},
        {"Beyblade [A]", {"Your monkey spins with its arms out and comes along with you.", "Hold A and move around."}},
        {"Still Beyblade [A]", {"Your monkey spins with its arms out, in one spot.", "Hold A. You can walk away from it."}},
        {"Fan [A]", {"Your arms stretch out and turn like a fan.", "Hold A."}},
        {"Ghost Animations", {"Your head and hands follow you slowly, like a ghost."}},
        {"Minecraft Animations [A / B]", {"Your monkey moves like a Minecraft player.", "Hold A to swing your arms. Hold B to reach out where your right hand points."}},
        {"Laggy Rig", {"Your monkey only moves twice a second, as if you had bad internet."}},
        {"Flash Rig", {"Your monkey flickers in and out very fast."}},
        {"Double Rig", {"Looks like two of you, side by side."}},
        {"Double Orbit Rig", {"Looks like two of you, with one circling the other."}},
        {"Update Rig [A]", {"Your monkey only moves when you say so.", "Move somewhere else, then press A to show it there."}},
        {"Freeze Rig Limbs", {"Your arms and head keep their pose while you move around.", "Make a pose, then switch it on."}},
        {"Freeze Rig Body", {"Your body stays in place while your head and hands move."}},
        {"Freeze Rig", {"Your monkey stays in one spot but still copies your moves."}},

        {"Low Gravity", {"Less than half of normal gravity, for higher jumps."}},
        {"Moon Gravity", {"Gravity like on the Moon, for very high jumps."}},
        {"Mars Gravity", {"Gravity like on Mars."}},
        {"Zero Gravity", {"You float and never fall.", "Switch it on and push off something."}},
        {"High Gravity", {"You fall faster and jump lower."}},
        {"Jupiter Gravity", {"Gravity like on Jupiter. You can hardly jump."}},
        {"Reverse Gravity", {"You fall upwards.", "Switch it on under a roof, or you keep going up."}},
        {"Gravity Where You Look", {"You fall towards wherever you look.", "Switch it on and look where you want to fall."}},
        {"Gravity to Right Hand", {"You fall towards your right hand.", "Hold your right hand out where you want to fall."}},
        {"Pulsing Gravity", {"Gravity keeps getting stronger and weaker."}},
        {"Feather Falling", {"You fall slowly, like a feather."}},
        {"Gentle Landing", {"You fall normally but slow down just before the ground."}},
        {"Float [Hold RT]", {"Turns gravity off for you.", "Hold right trigger to float. Let go to fall."}},
        {"Slam Down [LT]", {"Pulls you down to the ground fast.", "Hold left trigger in the air."}},

        {"Platforms [Grips]", {"Makes a platform under your hand that you can climb on. Only you see it.", "Hold left grip or right grip to make one. Let go and it disappears."}},
        {"Use Triggers Instead", {"Platforms use the triggers instead of the grips.", "Switch this on together with Platforms."}},
        {"Platforms Stay 5 Seconds", {"Platforms stay for 5 seconds after you let go.", "Switch this on together with Platforms."}},
        {"Rainbow Platforms", {"Platforms change through all the colors.", "Switch this on together with Platforms."}},
        {"Platform Outlines", {"Gives cube platforms a black edge.", "Switch this on together with Platforms, with Platform Shape on Cube."}},
        {"Non-Sticky Platforms", {"Platforms lie flat under your hand, so you stand on them instead of holding on.", "Switch this on together with Platforms."}},
        {"Platform Gravity", {"Platforms drop to the ground when you let go.", "Switch this on together with Platforms."}},
        {"Platform Gun [RG + RT]", {"Shoots platforms to where you aim. They last 5 seconds.", "Hold right grip to aim, then hold right trigger."}},
        {"Platform Size", {"How big platforms are."}},
        {"Platform Shape", {"The shape of your platforms."}},
        {"Platform Color", {"The color of platforms, Air Walk, Drop Platform and Big Floor."}},
        {"Air Walk [Hold X]", {"Puts a floor under you that comes along, so you can walk on air.", "Hold X. Let go and the floor is gone."}},
        {"Drop Platform [A]", {"Drops a big platform under you that stays there.", "Press A in the air. The newest 12 stay."}},
        {"Ice Trail [Grips]", {"Leaves a trail of ice behind your hand that you can climb. It lasts 3 seconds.", "Hold left grip or right grip and move that hand."}},
        {"Big Floor Below You", {"A huge floor under you that stays in one place.", "Switch it on where you want it. Switch it off to remove it."}},

        {"Teleport Gun [RG + RT]", {"Takes you to the spot you aim at.", "Hold right grip to aim, then pull right trigger."}},
        {"Airstrike [RG + RT]", {"Takes you high above the spot you aim at and drops you on it.", "Hold right grip to aim, then pull right trigger."}},
        {"Ender Pearl [Throw with LG]", {"A pearl that takes you to where it lands.", "Hold left grip to hold the pearl, swing your left hand and let go to throw it."}},
        {"Portal Gun [RG + RT / LT]", {"Makes two portals. Walk into one to come out of the other.", "Hold right grip to aim. Pull right trigger for the blue one and left trigger for the orange one."}},
        {"Checkpoint [RG / A]", {"Leaves a checkpoint you can go back to at any time.", "Hold right grip to place it at your hand. Press A to go back to it."}},
        {"Advanced Checkpoints [RG / LS / A]", {"Up to 12 checkpoints at the same time.", "Press right grip to place one. Push left stick sideways to pick one (it turns orange), then press A to go there."}},
        {"C4 [RG / A]", {"A bomb that blasts you away.", "Hold right grip to place it at your hand. Stand next to it and press A."}},
        {"Teleport Up", {"Takes you 10 metres up."}},
        {"Teleport Down", {"Takes you 10 metres down, also through the floor. Undo Last Teleport brings you back."}},
        {"Right Grapple [RT]", {"A grappling hook on your right hand.", "Point your right hand at something and hold right trigger to be pulled there."}},
        {"Left Grapple [LT]", {"A grappling hook on your left hand.", "Point your left hand at something and hold left trigger to be pulled there."}},
        {"Blink Forward [B]", {"Jumps 5 metres ahead in an instant, also through walls.", "Look where you want to go and press B."}},
        {"Blink Up [X]", {"Jumps 5 metres up in an instant.", "Press X."}},
        {"Rewind [Hold LG]", {"Takes you back the way you came, up to 15 seconds.", "Hold left grip. Let go where you want to stop."}},
        {"Save Spot 1", {"Remembers where you are as spot 1.", kSpot}},
        {"Go to Spot 1", {"Takes you to spot 1.", "Use Save Spot 1 first, then press this."}},
        {"Save Spot 2", {"Remembers where you are as spot 2.", kSpot}},
        {"Go to Spot 2", {"Takes you to spot 2.", "Use Save Spot 2 first, then press this."}},
        {"Save Spot 3", {"Remembers where you are as spot 3.", kSpot}},
        {"Go to Spot 3", {"Takes you to spot 3.", "Use Save Spot 3 first, then press this."}},
        {"Undo Last Teleport", {"Takes you back to where you were before your last teleport."}},
        {"Show Saved Spots", {"Shows a colored column at every spot you saved."}},

        {"Spawn Cube", {"Puts a solid cube in front of you. Only you see what you build.", kBuild}},
        {"Spawn Ball", {"Puts a solid ball in front of you.", kBuild}},
        {"Spawn Column", {"Puts a tall column in front of you.", kBuild}},
        {"Spawn Wall", {"Puts a wall in front of you.", kBuild}},
        {"Spawn Ramp", {"Puts a ramp in front of you.", kBuild}},
        {"Spawn Stairs", {"Puts stairs in front of you that go up.", kBuild}},
        {"Spawn Tower", {"Puts a twisted tower in front of you.", kBuild}},
        {"Spawn Bridge", {"Puts a long bridge in front of you.", kBuild}},
        {"Spawn Arch", {"Puts an arch in front of you.", kBuild}},
        {"Spawn Room", {"Puts a closed room around you.", "Press it. Undo Last Piece takes the walls away one by one."}},
        {"Spawn Parkour", {"Puts a row of blocks in front of you to jump along.", kBuild}},
        {"Throw Balls [A]", {"Throws balls that roll and bounce. They last 5 seconds.", "Point your right hand and press A."}},
        {"Air Draw [RT]", {"Draws in the air with your right hand.", "Hold right trigger and move your hand. Brush Size and Build Color change the line."}},
        {"Rainbow Draw [RT]", {"Draws in the air in all colors.", "Hold right trigger and move your right hand. Brush Size changes the line."}},
        {"Draw Gun [RG + RT]", {"Draws on walls and floors from far away.", "Hold right grip to aim, then hold right trigger to draw."}},
        {"Build Color", {"The color of what you build, throw and draw."}},
        {"Brush Size", {"How thick your drawing is."}},
        {"Undo Last Piece", {"Removes the last piece you built."}},
        {"Clear Builds", {"Removes everything you built."}},
        {"Clear Drawing", {"Removes everything you drew."}},

        {"Left Hand Trail", {"Your left hand leaves a trail of dots. Only you see it."}},
        {"Right Hand Trail", {"Your right hand leaves a trail of dots. Only you see it."}},
        {"Rainbow Trails", {"Hand trails change through all the colors.", "Switch this on together with a hand trail."}},
        {"Breadcrumbs", {"Leaves dots behind you for 30 seconds, so you can find your way back."}},
        {"Halo", {"A golden ring turns above your head. Only you see it."}},
        {"Crown", {"A golden crown on your head. Only you see it."}},
        {"Orbiting Balls", {"Four balls circle around you. Only you see them."}},
        {"Body Ring", {"A rainbow ring moves up and down around you. Only you see it."}},
        {"Hand Cubes", {"A small cube turns above each hand. Only you see them."}},
        {"Wings", {"Flapping wings on your back. Only you see them.", "Switch it on and look behind you. They don't make you fly."}},
        {"Tail", {"A tail that swings behind you. Only you see it."}},
        {"Fireflies", {"Little lights fly around you. Only you see them."}},
        {"Sparkle Hands", {"Colored sparkles around your hands. Only you see them."}},
        {"Laser Pointers", {"A red laser from each hand, where it points. Only you see them."}},
        {"Jump Trajectory", {"Dots show where you will land.", "Switch it on and start moving. The dots end where you would land."}},
        {"Disco Floor", {"Colored tiles light up under you. Only you see them."}},

        {"Weight Monkey", {"A dumbbell floats in front of you. Every lift makes your monkey more muscular. Only you see it.", "Grab it with grip, lower your hand, then curl it up to your shoulder. Five lifts is the most. Switch it off to go back to normal."}},
        {"Workout Monkey", {"You start as a round, smooth monkey. The more you run, the slimmer you get, until you are normal and then muscular. Only you see it.", "Run and climb. It takes a few minutes. Switch it off to start over."}},
        {"No Limb Mode", {"Hides your own monkey and shows a ball on each hand. Only you see it."}},
        {"Remove Cosmetics", {"Hides the cosmetics on your own head, so they don't block your view. Others still see them."}},
        {"Info Watch", {"A watch on your left wrist with the time and your FPS. Only you see it.", "Look at the back of your left wrist."}},
        {"Velocity Label", {"Shows your speed above your right hand. It turns green at full speed."}},
        {"Audio Visualizer", {"A disc on the floor under you grows when you talk. Only you see it."}},
        {"Show Pointers", {"Shows a dot in front of each hand, where you press the menu. Only you see them."}},
        {"Visualize Map Triggers", {"Shows see-through boxes where the game loads another map."}},
        {"Visualize Network Triggers", {"Shows red see-through boxes where the game joins another lobby."}},
        {"Visualize Wind Barriers", {"Shows blue see-through boxes where wind pushes you."}},
        {"Enable Snow", {"Covers the forest in snow, only for you.", "Switch it on in the forest."}},
        {"Remove Leaves", {"Hides the leaves on the trees, so you can see the branches. Only for you."}},
        {"Disable Ambience", {"Turns off background sounds, such as birds and wind."}},
        {"Custom Skybox Color", {"Gives the sky the colors of your menu theme, only for you.", "Pick the colors with Theme in Menu Settings."}},
        {"Nickname Overlay", {"Shows your own name above your right wrist."}},
        {"Nickname Length Overlay", {"Shows how many letters your own name has."}},
        {"Color Overlay", {"Shows the color code of your monkey above your right wrist."}},
        {"Gravity Overlay", {"Shows how strong gravity is above your right wrist."}},
        {"Time Scale Overlay", {"Shows how fast time goes above your right wrist. 1.00 is normal."}},
        {"Heartbeat Overlay", {"A little beat above your right wrist that shows the game is running."}},
        {"Ping Overlay", {"Shows how long the server takes to answer you, in milliseconds."}},

        {"Morning", {"Makes it morning, only for you."}},
        {"Day", {"Makes it day, only for you."}},
        {"Evening", {"Makes it evening, only for you."}},
        {"Night", {"Makes it night, only for you."}},
        {"Next Time of Day", {"Moves the sky on to the next time of day."}},
        {"Previous Time of Day", {"Moves the sky back to the time of day before."}},
        {"Fast Day Cycle", {"The time of day changes every 4 seconds, only for you."}},
        {"Reset Time", {"Gives you the game's own time of day again."}},
        {"Rain", {"Makes it rain, only for you."}},
        {"Clear Skies", {"Stops the rain, only for you."}},
        {"No Fog", {"Removes the fog, so you can see further."}},
        {"White Fog", {"Fills the map with white fog, only for you."}},
        {"Pink Fog", {"Fills the map with pink fog, only for you."}},
        {"Blue Fog", {"Fills the map with blue fog, only for you."}},
        {"Toxic Fog", {"Fills the map with green fog, only for you."}},
        {"Rainbow Fog", {"Fills the map with fog that changes color, only for you."}},
        {"Fullbright", {"Lights everything up, so dark places are easy to see."}},

        {"Pico 4 Physics", {"Your hands lead a swing and glide past where you stop, like on a Pico 4.", "Switch it on and move normally. It replaces Predictions."}},
        {"Predictions", {"Moves your hands a little ahead of your real ones, so pushes are stronger.", "Switch it on and move normally. Prediction Amount sets how far."}},
        {"Prediction Amount", {"How far ahead Predictions moves your hands."}},
        {"Smooth Turn [RS]", {"Turns you smoothly instead of in steps.", "Push right stick to the left or right. Turn Speed sets how fast."}},
        {"Turn Speed", {"How fast Smooth Turn turns you."}},
        {"Quick 180 [RS Down]", {"Turns you right round in an instant.", "Pull right stick down."}},
        {"Spin", {"Turns you round and round. This can make you dizzy."}},
        {"Long Arms", {"Makes your arms longer, so you reach further.", "Switch it on. Arm Length sets how long."}},
        {"Arm Length", {"How long every long arms mod makes your arms."}},
        {"Extenders [RT]", {"Your arms grow longer by themselves and you pull them back in.", "Hold right trigger to shorten them. Let go and they grow to Arm Length."}},
        {"Stick Long Arms", {"Pushes your hands further out, as if you were holding sticks.", "Switch it on. Arm Length sets how far."}},
        {"Multiplied Long Arms", {"The further you reach, the longer your arms get.", "Switch it on and stretch your arms. Arm Length sets how much."}},
        {"Vertical Long Arms", {"Longer arms only when you reach up or down.", "Switch it on. Arm Length sets how much."}},
        {"Horizontal Long Arms", {"Longer arms only when you reach forward or sideways.", "Switch it on. Arm Length sets how much."}},
        {"Slide Control", {"Lets you steer while you slide on ice."}},
        {"Slippery Hands", {"Everything is as slippery as ice."}},
        {"Grippy Hands", {"Nothing is slippery, not even ice."}},
        {"Noclip [RT]", {"You go through walls and floors.", "Hold right trigger. You fall through the floor too, so use it with a fly mod."}},
        {"Wall Walk [Grips]", {"Walls become your floor, so you can walk on them.", "Put a hand on a wall and hold left grip or right grip."}},
        {"Legitimate Wall Walk [Grips]", {"Pulls you gently to the wall, weaker than Wall Walk, so it feels more like normal climbing.", "Hold left grip or right grip with that hand near a wall."}},
        {"Wall Helper [RG]", {"Keeps you close to a wall when you push off it.", "Hold right grip while you climb. Pull a trigger as you push off to go higher."}},
        {"Play Space Drag [Grips]", {"Grab the air and pull yourself along.", "Hold left grip or right grip and pull your hand towards you."}},
        {"Auto Walk [LS]", {"Your hands walk by themselves.", "Stand on the ground and push left stick where you want to go."}},
        {"Auto Funny Run [RG]", {"Your hands run very fast by themselves.", "Stand on the ground and hold right grip."}},
        {"Auto Pinch Climb [RG]", {"Both hands climb by themselves, as if you pinched a wall.", "Face a pole or narrow wall and hold right grip."}},
        {"Auto Elevator Climb [RG]", {"Your right hand climbs by itself.", "Face a wall and hold right grip."}},
        {"Flick Jump [A]", {"Your right hand shoots down to push you up.", "Stand near the ground and press A."}},
        {"Throw Controllers [X / A]", {"Your hand flies off and falls, as if you threw the controller.", "Swing your hand and hold X for the left one or A for the right one."}},
        {"Controller Flick [X / A]", {"Your hand keeps flying the way it was going, as if tracking was lost.", "Swing your hand and hold X for the left one or A for the right one."}},
        {"Flip Hands", {"Your left and right hand swap places."}},
        {"Freeze Left Hand", {"Your left hand stays still compared to your head."}},
        {"Freeze Right Hand", {"Your right hand stays still compared to your head."}},
        {"Lock Height", {"You stay at the same height and only move sideways.", "Jump to the height you want and switch it on."}},
        {"Clockwise Rotating Playspace", {"Slowly turns you to the right all the time."}},
        {"Counter Clockwise Rotating Playspace", {"Slowly turns you to the left all the time."}},
        {"Zero Gravity Menu", {"You don't fall while the menu is open."}},
        {"Freeze Player in Menu", {"You stay still while the menu is open, also in mid air."}},
        {"Rumble", {"Both controllers keep vibrating."}},

        {"Bass Sound Spam [RG]", {"Plays a bass drum over and over.", kSpam}},
        {"Metal Sound Spam [RG]", {"Plays a metal hit over and over.", kSpam}},
        {"Wolf Sound Spam [RG]", {"Plays a wolf over and over.", kSpam}},
        {"Cat Sound Spam [RG]", {"Plays a cat over and over.", kSpam}},
        {"Turkey Sound Spam [RG]", {"Plays a turkey over and over.", kSpam}},
        {"Frog Sound Spam [RG]", {"Plays a frog over and over.", kSpam}},
        {"Bee Sound Spam [RG]", {"Plays a bee over and over.", kSpam}},
        {"Squeak Sound Spam [RG]", {"Plays two squeaks in turn.", kSpam}},
        {"Okay Sound Spam [RG]", {"Plays the \"okay\" sound over and over.", kSpam}},
        {"Scream Sound Spam [RG]", {"Plays a scream over and over.", kSpam}},
        {"Slap Sound Spam [RG]", {"Plays a slap over and over.", kSpam}},
        {"Jmancurly Sound Spam [RG]", {"Plays the \"okay\" and scream sounds, mixed at random.", kSpam}},
        {"Random Sound Spam [RG]", {"Plays random sounds from the whole game.", kSpam}},
        {"High Pitch Sound Spam [RG]", {"Plays a very high sound over and over.", kSpam}},
        {"Ding Sound Spam [RG]", {"Plays a ding over and over.", kSpam}},
        {"Crystal Sound Spam [RG]", {"Plays random crystal sounds.", kSpam}},
        {"Piano Sound Spam [RG]", {"Plays random piano notes.", kSpam}},
        {"Big Crystal Sound Spam [RG]", {"Plays the big crystal over and over.", kSpam}},
        {"Pan Sound Spam [RG]", {"Plays a hit on a pan over and over.", kSpam}},
        {"AK-47 Sound Spam [RG]", {"Plays gunshots over and over.", kSpam}},
        {"Siren Sound Spam [RG]", {"Plays two notes in turn, like a siren.", kSpam}},
        {"Tick Sound Spam [RG]", {"Plays a tick over and over.", kSpam}},
        {"Custom Sound Spam [RG]", {"Plays the sound you picked in Custom Sound ID.", kSpam}},
        {"Override Tap Sound", {"Also plays your own sound when a hand touches something. Only you hear it.", "Pick a sound in Custom Sound ID, then switch this on."}},
        {"Custom Sound ID", {"Picks one of the game's 340 sounds, by number, for Custom Sound Spam and Override Tap Sound.", "Press it for the next sound. It plays, so you hear which one it is. Use the +10 and +50 buttons to go faster."}},
        {"Sound ID +10", {"Moves Custom Sound ID on by 10 and plays that sound."}},
        {"Sound ID +50", {"Moves Custom Sound ID on by 50 and plays that sound."}},
        {"Sound ID -1", {"Moves Custom Sound ID back by 1 and plays that sound."}},
        {"Sound Volume", {"How loud the sounds in this tab are."}},
        {"Low Quality Microphone", {"Makes your voice sound bad to others, like an old phone."}},
        {"High Quality Microphone", {"Makes your voice sound clearer to others."}},
        {"Piano F", {"Plays a low F.", kNote}},
        {"Piano F#", {"Plays an F sharp.", kNote}},
        {"Piano G", {"Plays a G.", kNote}},
        {"Piano G#", {"Plays a G sharp.", kNote}},
        {"Piano A", {"Plays an A.", kNote}},
        {"Piano A#", {"Plays an A sharp.", kNote}},
        {"Piano B", {"Plays a B.", kNote}},
        {"Piano C", {"Plays a C.", kNote}},
        {"Piano C#", {"Plays a C sharp.", kNote}},
        {"Piano D", {"Plays a D.", kNote}},
        {"Piano D#", {"Plays a D sharp.", kNote}},
        {"Piano E", {"Plays an E.", kNote}},
        {"Piano High F", {"Plays a high F.", kNote}},

        {"Mute Microphone", {"Nobody can hear you. MIC OFF stays in view so you don't forget. Works in every lobby."}},
        {"VRChat Mic Indicators [B]", {"Shows whether your microphone is on, and gives you a mute button.", "Press B to mute or unmute."}},
        {"Microphone Feedback", {"You hear your own voice, as others hear it."}},
        {"Reload Microphone", {"Restarts your microphone. Try it if nobody can hear you."}},

        {"Speed", {"Shows how fast you are moving.", kWrist}},
        {"Height", {"Shows how high up you are.", kWrist}},
        {"FPS", {"Shows how many frames per second you get.", kWrist}},
        {"Clock", {"Shows the time.", kWrist}},
        {"Lobby Type", {"Shows whether the lobby is public, private or modded.", kWrist}},
        {"Distance Travelled", {"Shows how far you have moved. Reset Distance starts it again.", kWrist}},
        {"Compass", {"Shows which way you are facing.", kWrist}},
        {"Stopwatch", {"Counts the time since you switched it on.", "Look just above your right wrist. Switch it off and on to start again."}},
        {"Coordinate Overlay", {"Shows your exact place on the map.", kWrist}},
        {"Playtime Overlay", {"Shows how long you have been playing.", kWrist}},
        {"Frame Counter Overlay", {"Counts every frame since the game started.", kWrist}},
        {"Frametime Counter", {"Shows how long each frame takes. Lower is smoother.", kWrist}},
        {"Average FPS Counter", {"Shows your average frames per second since you started.", kWrist}},
        {"Memory Overlay", {"Shows how much memory the game uses.", kWrist}},
        {"Angle Overlay", {"Shows which way your head is turned and tilted, in degrees.", kWrist}},
        {"Reset Distance", {"Sets Distance Travelled back to zero."}},

        {"Hz", {"How many frames per second the game runs at. More is smoother, less saves battery."}},
        {"Low Detail Models", {"Uses simpler models, so the game runs faster."}},
        {"Potato Textures", {"Makes textures blurry, so the game runs faster."}},
        {"No Edge Smoothing", {"Edges look rougher, but the game runs faster."}},
        {"Short View Distance", {"Hides everything more than 60 metres away, so the game runs faster."}},
        {"Mute Game", {"Turns off all of the game's sound."}},
        {"Half Volume", {"Makes the game half as loud."}},

        {"Turn Everything Off", {"Switches off every mod at once. Your menu settings stay as they are."}},
        {"ImGui Menu", {"Turns the menu into a window that floats in front of you.", "Press the menu button to open or close it. Point and pull the trigger to click, hold grip to move it."}},
        {"Watch Menu", {"Puts a watch on your left wrist that opens a see-through screen with every mod.", "Tap the watch with your right hand to open or close it. Press the buttons with your finger. Hold grip next to the screen to move it."}},
        {"Theme", {"The colors of the menu."}},
        {"Rainbow Menu", {"The menu changes through all the colors."}},
        {"Menu Size", {"How big the menu is."}},
        {"Click Sound", {"The sound of the menu's buttons."}},
        {"Click Volume", {"How loud the menu's buttons are."}},
        {"Vibration", {"How strongly the controller vibrates when you press a button."}},
        {"Right Hand Menu [B]", {"Moves the menu to your right hand. You press it with your left.", "Hold B to open the menu instead of Y."}},
        {"Flip Menu", {"Puts the menu on the other side of your hand."}},
        {"Outline Menu", {"Gives the menu a bright edge."}},
        {"Checkbox Buttons", {"Shows a checkbox in front of every mod."}},
        {"Rainbow Text", {"The menu's text changes through all the colors."}},
        {"Lowercase Mode", {"Writes the menu in small letters."}},
        {"Uppercase Mode", {"Writes the menu in capital letters."}},
        {"Small-Caps Text", {"Writes the menu in small capital letters."}},
        {"Underline Text", {"Underlines the menu's text."}},
        {"Strikethrough Text", {"Puts a line through the menu's text."}},
        {"Hide Pointer", {"Hides the small ball or laser you press the menu with. You can still press."}},
        {"Disable Page Number", {"Hides the page numbers."}},
        {"Disable Menu Title", {"Hides the title at the top of the menu."}},
        {"Disable Disconnect Button", {"Removes the Disconnect button, so you can't press it by accident."}},
        {"Disable Search Button", {"Removes the search button."}},
        {"Disable Return Button", {"Removes the Return button.", "Close the menu and open it again to go back."}},
        {"Alphabetize Menu", {"Sorts the categories and mods from A to Z."}},
        {"Slow Gradient Fade", {"The menu's colors fade three times slower."}},
        {"Flip Gradients", {"The menu's colors flow the other way."}},
        {"Swap Button Colors", {"Gives the side, Return, Disconnect and search buttons the bright color."}},
        {"Slow FPS Counter", {"The menu's FPS number changes every 3 seconds, so it is easier to read."}},
        {"Gripless Guns", {"Guns always aim, without holding grip.", "Switch it on, then use any mod with gun in its name."}},
        {"Triggerless Guns", {"Guns fire as soon as you aim, without the trigger.", "Switch it on, then hold grip with any mod that has gun in its name."}},
        {"Swap Gun Hand", {"You aim guns with your left hand.", "Switch it on, then use left grip and left trigger for guns."}},
        {"Smooth Gun Pointer", {"The dot you aim with moves smoothly instead of shaking."}},
        {"Hide Enabled Mods List", {"Hides the list of mods that are on, at the top left of your view."}},
        {"Hide FPS", {"Hides the FPS number in the menu."}},
        {"Tag Status", {"Shows if you are tagged. Not host means that someone else decides who is tagged, so only Tag Self and No Tag Freeze work.", "It updates by itself. You are the host of a lobby that you made or were in first."}},
        {"Tag Self", {"Tags you. If you aren't the host, it takes you to a tagged player's hand and brings you back.", "Press it once."}},
        {"Untag Self", {"Untags you. Works when you are the host of a tag or infection lobby. If nobody else is tagged, the game picks someone, and that can be you again.", "Press it once."}},
        {"Anti Tag", {"Untags you a moment after you get tagged. Works when you are the host of a tag or infection lobby."}},
        {"No Tag Freeze", {"You can keep moving when you get tagged. It also works when you aren't the host."}},
        {"Infection to Tag", {"One player is it, however many are in the lobby. Works when you are the host."}},
        {"Tag to Infection", {"Infection, also with only a few players in the lobby. Works when you are the host."}},
        {"Lobby Status", {"Shows if this tab works now. It works on players who agreed, and on everyone in the private lobby HYPERVIPER. If you aren't the host, get tagged first. Tagging then takes you to each player.", "Use Ask to Join in a private or modded lobby with a tag mode."}},
        {"Ask to Join", {"For 60 seconds, players can agree to be tagged by your menu with a hand on their head for 3 seconds. The same sign stops it at any time.", "First send them a message with what the sign means. Then press this."}},
        {"Tag Gun [RG + RT]", {"Tags the player you point at. If you aren't the host, it takes you there. Only players who agreed.", "Hold right grip to aim, then pull right trigger."}},
        {"Untag Gun [RG + RT]", {"Untags the player you point at. Only players who agreed, and only as the host.", "Hold right grip to aim, then pull right trigger."}},
        {"Tag All Except Gun [RG + RT]", {"Tags everyone but you and the player you point at. If you aren't the host, it takes you there. Only players who agreed.", "Hold right grip to aim, then pull right trigger."}},
        {"Tag All", {"Tags everyone else, one after another. In tag, only one player can be it. If you aren't the host, it takes you to each of them. Only players who agreed.", "Press it once."}},
        {"Untag All", {"Untags everyone else. Only players who agreed, and only as the host.", "Press it once."}},
        {"Tag Random", {"Tags someone who isn't tagged. If you aren't the host, it takes you there. Only players who agreed.", "Press it once."}},
        {"Tag Nearest", {"Tags the closest player who isn't tagged. If you aren't the host, it takes you there. Only players who agreed.", "Press it once."}},
        {"Tag Farthest", {"Tags the farthest player who isn't tagged. If you aren't the host, it takes you there. Only players who agreed.", "Press it once."}},
        {"Tag Aura", {"While you are tagged, players near you get tagged. If you aren't the host, it takes you there. Only players who agreed."}},
        {"Grip Tag Aura [RG]", {"Like Tag Aura, but only while you hold right grip. Only players who agreed.", "Get tagged, then hold right grip."}},
        {"Untag Aura [RG]", {"Untags players near you. Only players who agreed, and only as the host.", "Hold right grip."}},
        {"Tag Aura All", {"Other tagged players tag everyone near them. Only players who agreed, and only as the host."}},
        {"Tag Aura Range", {"How far the auras in this tab reach: 2, 4 or 8 meters."}},
        {"No Tagging", {"Nobody can get tagged by touch. Only as the host of the private lobby HYPERVIPER, because it is for everyone."}},
        {"Projectile", {"Picks what the mods in this tab throw. It lists those that everyone in the lobby can see. They load a few seconds after you first press it.", "Press it for the next one. Use Previous Projectile and Skip 10 Projectiles to get around faster."}},
        {"Others See", {"Shows what the others in the lobby see you throw, and how many were sent. Cosmetics that aren't yours aren't in the list.", "It updates by itself. Press it to look again."}},
        {"Previous Projectile", {"Goes back to the projectile before this one."}},
        {"Skip 10 Projectiles", {"Moves on by 10 projectiles."}},
        {"Random Projectile", {"Every throw is a random projectile."}},
        {"Spam Projectile [A]", {"Drops 8 projectiles a second from your right hand. Everyone in the lobby sees them.", "Pick one with Projectile, then hold A."}},
        {"Projectile Launcher [RG]", {"Launches 8 fast projectiles a second where your right hand points. Everyone in the lobby sees them.", "Pick one with Projectile, then hold right grip and point."}},
        {"Projectile Gun [RG + RT]", {"Makes 8 projectiles a second where you point. Everyone in the lobby sees them fly there from your hand.", "Pick one with Projectile. Hold right grip to aim and pull the right trigger."}},
        {"Hide From Menu Users", {"Other HyperViper users in your lobby can't see your visual mods, your menu or what you press, or that you use it. You still see theirs."}},
    };
    return all;
}

std::string usual(Mod const& m) {
    if (m.kind == Mod::Toggle) return "Switch it on and it works by itself. Switch it off to stop.";
    if (m.kind == Mod::Action) return "Press it once each time you want it.";
    std::string s = "Press it for the next one: ";
    for (size_t i = 0; i < m.options.size(); i++) s += (i ? ", " : "") + std::string(m.options[i]);
    return s + ".";
}

constexpr std::array<short, 95> kWidths{
    278, 278, 355, 556, 556, 889, 667, 191, 333, 333, 389, 584, 278, 333, 278, 278, 556, 556, 556, 556, 556, 556, 556, 556,
    556, 556, 278, 278, 584, 584, 584, 556, 1015, 667, 667, 722, 722, 667, 611, 778, 722, 278, 500, 667, 556, 833, 722, 778,
    667, 778, 722, 667, 611, 722, 667, 944, 667, 667, 611, 278, 278, 278, 469, 556, 333, 556, 556, 500, 556, 556, 278, 556,
    556, 222, 222, 500, 222, 833, 556, 556, 556, 556, 333, 500, 278, 556, 500, 722, 500, 500, 500, 334, 260, 334, 584};
float widthOf(std::string_view s, bool capitals) {
    float sum = 0;
    for (char ch : s) {
        auto c = static_cast<unsigned char>(ch);
        int i = (capitals ? std::toupper(c) : c) - ' ';
        sum += i >= 0 && i < static_cast<int>(kWidths.size()) ? static_cast<float>(kWidths[static_cast<size_t>(i)]) / 1000 : 1;
    }
    return sum;
}
}

About aboutMod(Mod const& mod) {
    auto found = texts().find(mod.name);
    About a{found == texts().end() ? "" : found->second.what, ""};
    a.how = found == texts().end() || !found->second.how ? usual(mod) : found->second.how;
    if (mod.need == game::Need::Rig && mod.kind == Mod::Toggle) a.what += " Others see it too.";
    if (mod.name == "Hide From Menu Users")
        if (auto* gone = game::othersMissing()) {
            a.what = std::string("Sharing can't start, because the menu can't find ") + gone + ".";
            a.how = "Please send a picture of this. " + game::othersDetails().substr(0, 420) + ".";
        }
    auto among = [&mod](auto const& names) { return std::find(names.begin(), names.end(), mod.name) != names.end(); };
    if (among(Visuals::kNames) || among(Effects::kNames)) {
        for (std::string_view alone : {" Only you see it.", " Only you see them."})
            if (size_t at = a.what.find(alone); at != a.what.npos) a.what.erase(at, alone.size());
        a.what += " Only you and other HyperViper users see it.";
    }
    return a;
}
size_t aboutCount() { return texts().size(); }

std::vector<std::string> wrapped(std::string const& text, float width, bool capitals) {
    std::vector<std::string> lines{""};
    for (size_t at = 0; at < text.size();) {
        size_t end = std::min(text.find(' ', at), text.size());
        std::string word = text.substr(at, end - at), longer = lines.back() + (lines.back().empty() ? "" : " ") + word;
        if (!lines.back().empty() && widthOf(longer, capitals) > width) lines.push_back(word);
        else lines.back() = longer;
        at = end + 1;
    }
    return lines;
}

std::string aboutPage(Mod const& mod, Color c, bool capitals, int& lines) {
    auto words = aboutMod(mod);
    std::string text;
    char heading[24];
    auto byte = [](float v) { return static_cast<int>(std::clamp(v, 0.0f, 1.0f) * 255); };
    std::snprintf(heading, sizeof heading, "<color=#%02X%02X%02X>", byte(c.r), byte(c.g), byte(c.b));
    lines = 0;
    auto add = [&](std::string const& part, char const* before = "", char const* after = "") {
        for (auto& l : wrapped(part, menu::kAboutWidth / (menu::kAboutLine / 1.15f) * 0.95f, capitals))
            text += (lines++ ? "\n" : "") + (before + l) + after;
    };
    add("What it does", heading, "</color>");
    add(words.what);
    add("");
    add("How to use it", heading, "</color>");
    add(words.how);
    return text;
}
