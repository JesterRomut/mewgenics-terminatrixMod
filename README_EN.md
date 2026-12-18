# C-X Mod

![Insert text here](stages_preview.png)

**C-X** is a new robotic cat with a liquid metal skin over a metal alloy endoskeleton. In her House Boss battle, she shapeshifts into mini-boss cats you have encountered and wields their abilities.

She carries a devastating **Plasma Cannon**—strike C-X while she's charged to deplete her charges and permanently disable the cannon.

Beyond the cannon, C-X is armed with a flamethrower, a circular saw, and more. Most notably, the fur on her ears and tail disperses pheromones, so watch out when she's getting close!

She can also inject nanomachines to take control of other machines (in combat this overlaps with her charm ability, so it's lore-only). After defeating C-X, you can use this technology to recruit friendly robotic cats to your side.

## Installation

1. Requires **Mewtator** and **Mewjector** (Remember to launch the game from Mewtator!)
2. Required dependency: **[MewCatPartFrameWork](https://www.nexusmods.com/mewgenics/mods/489)** ([GitHub](https://github.com/Pseudonym-Tim/mew-cat-part-framework))
3. Copy the `TerminatrixMod` folder into your `mods` directory

**As a content mod, it is strongly recommended to back up your save files before installing!!**

## How to Fight

### House Boss

- New Save: Defeat Hitler III
- Existing Save (after defeating Hitler III): Complete any adventure
- **Cheat**: Enter `TriggerProgressionUnlock debug_unlock_terminatrix` in the console to queue C-X into the House Boss countdown

### Debug

- **Any Combat** (e.g., Combat Debug from the Mewgenics Debug page): Enter `spawn Terminatrix` in the console
- **Event**: `Debug_FightTerminatrix` — pick the option to jump straight into the House Boss map

## Combat Mechanics

### Plasma Cannon

- On C-X's last turn of each round, if she has charge stacks and a cat is in range, she fires the Plasma Cannon in a straight line for 30 damage + Stun. She does not move before firing, so it can be dodged.
- C-X normally charges at the start of each round, gaining 12 charge stacks.
- Taking more than 1 damage while charged removes 1 stack. Depleting all stacks causes the cannon to misfire, disabling it for the rest of the battle and stunning her for 1 turn.
- *If C-X doesn't fire at the end of a round, her remaining stacks carry over to the next round, and she won't recharge at the start of that round. You can use this to finish breaking her cannon.*

### Shapeshift: C-1000-like Mechanics

- C-X shapeshifts into Lucy, Marshmallow, Morana, and Alice, using each class's abilities. Transforming clears her debuffs and grants 25 Brace stacks; each hit removes 1 Brace, and losing all stacks forces her back into her base form.
- Once she has cycled through all four forms, she stops shapeshifting and only attacks with her Plasma Cannon (if available), flamethrower, and circular saw.
- *C-X has no Brace in her base form, so go all out.*

### C-800-like Mechanics

- While in her base form, her liquid metal skin peels away as her HP drops, eventually exposing her full endoskeleton.
- Every time one of your cats uses an ability, C-X moves 1 tile closer. Once adjacent, she charms that cat for 1 turn and reduces its Strength and Dexterity by 1. Charm does not stack, but the Strength and Dexterity debuff does.
- *The Strength and Dexterity reduction means stat-reliant cats deal less damage to your team while charmed... at the cost of lower damage output afterward!*

## How to be friend

- Defeating C-X rewards a quest item that lets a friendly C-800 join your party
- Equip the quest item and find friendly C-X at the Glowing Orb in The End or the Volcano in Jurassic
- *Couldn't think of a proper questline yet, so enjoy brainwashing Terminators in the meantime*

### Friendly C-1000 (Added in v1.1.0)

- Defeating C-X on Hard difficulty rewards a quest item that lets a friendly C-1000 join your party
- By default, the friendly C-1000 keeps its original AI—but since adventure enemies rarely include player cats, its shapeshifting is practically useless
- Take the friendly C-1000 to the Rift and clear its event to upgrade its AI, permanently teaching it to shapeshift into your allied cats
- *C-1000's kit was built purely to counter player cats, it even loses to C-800 in a head-to-head. So this mod adds an ally-copying upgrade to keep it viable.*

## Known Issues

- Intro cutscene reuses the rematch cutscene: Full intro animation was out of budget, artist burned out
- No rewards for beating C-X above Hard difficulty: haven't thought of what to add yet

## Feedback & Bug Reporting

Github Issues

Discord：[Join](https://discord.gg/7A7eQuVT8a)

## Credits

Kernschmelze\
ADK

Skynet (LLM): Decompilation, code and translation only

## Source

Code: PolyForm Noncommercial 1.0.0\
Art Assets: CC-BY-NC-SA
