// ArenaFramework

#include "ArenaGameplayTags.h"

namespace ArenaGameplayTags
{
	// --- Input ---
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Input_Move, "Arena.Input.Move", "Movement input (WASD).");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Input_Look, "Arena.Input.Look", "Look/aim input (mouse).");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Input_Jump, "Arena.Input.Jump", "Jump input.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Input_Crouch, "Arena.Input.Crouch", "Crouch input.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Input_Fire, "Arena.Input.Fire", "Primary fire input.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Input_NextWeapon, "Arena.Input.NextWeapon", "Next weapon input.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Input_PrevWeapon, "Arena.Input.PrevWeapon", "Previous weapon input.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Input_Scoreboard, "Arena.Input.Scoreboard", "Hold-to-show scoreboard input.");

	// --- Abilities ---
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Ability_Weapon_Fire, "Arena.Ability.Weapon.Fire", "Weapon fire ability.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Ability_Weapon_Switch, "Arena.Ability.Weapon.Switch", "Weapon switch ability (Q3: 200ms lower + 250ms raise).");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Ability_Death, "Arena.Ability.Death", "Death handling ability.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Ability_Respawn, "Arena.Ability.Respawn", "Respawn ability (Q3: fire-to-respawn after 1.7s).");

	// --- States ---
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_Dead, "Arena.State.Dead", "Owner is dead, awaiting respawn.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_Weapon_Switching, "Arena.State.Weapon.Switching", "Weapon switch in progress; blocks firing.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_Movement_Knockback, "Arena.State.Movement.Knockback", "Knockback friction-lockout window (Q3 PMF_TIME_KNOCKBACK).");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_Powerup_Quad, "Arena.State.Powerup.Quad", "Quad Damage active (x3 damage).");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_Powerup_Haste, "Arena.State.Powerup.Haste", "Haste active (x1.3 speed and fire rate).");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_Powerup_Regen, "Arena.State.Powerup.Regen", "Regeneration active.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_Powerup_Invisibility, "Arena.State.Powerup.Invisibility", "Invisibility active.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_Powerup_BattleSuit, "Arena.State.Powerup.BattleSuit", "Battle Suit active (radial immunity, half direct damage).");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_Powerup_Flight, "Arena.State.Powerup.Flight", "Flight active.");

	// --- Damage pipeline flags ---
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Damage_NoArmor, "Arena.Damage.NoArmor", "Armor does not absorb this damage (falling/telefrag/hurt triggers).");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Damage_Radial, "Arena.Damage.Radial", "Splash/radial damage (BattleSuit negates).");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Damage_NoProtection, "Arena.Damage.NoProtection", "Bypasses all protection (void kill volumes, telefrag).");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Damage_Environmental, "Arena.Damage.Environmental", "World damage (lava/falling/drowning): no self-damage halving, no knockback (Q3 attacker=world).");

	// --- SetByCaller data ---
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Data_Damage, "Arena.Data.Damage", "SetByCaller magnitude: base damage.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Data_Knockback, "Arena.Data.Knockback", "SetByCaller magnitude: knockback override.");

	// --- Means of death (Q3 modNames, g_combat.c:286-318) ---
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Mod_Gauntlet, "Arena.Damage.Mod.Gauntlet", "MOD_GAUNTLET (Humiliation).");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Mod_Machinegun, "Arena.Damage.Mod.Machinegun", "MOD_MACHINEGUN");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Mod_Shotgun, "Arena.Damage.Mod.Shotgun", "MOD_SHOTGUN");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Mod_Grenade, "Arena.Damage.Mod.Grenade", "MOD_GRENADE (direct hit)");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Mod_GrenadeSplash, "Arena.Damage.Mod.GrenadeSplash", "MOD_GRENADE_SPLASH");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Mod_Rocket, "Arena.Damage.Mod.Rocket", "MOD_ROCKET (direct hit)");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Mod_RocketSplash, "Arena.Damage.Mod.RocketSplash", "MOD_ROCKET_SPLASH");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Mod_Plasma, "Arena.Damage.Mod.Plasma", "MOD_PLASMA");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Mod_PlasmaSplash, "Arena.Damage.Mod.PlasmaSplash", "MOD_PLASMA_SPLASH");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Mod_Railgun, "Arena.Damage.Mod.Railgun", "MOD_RAILGUN");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Mod_Lightning, "Arena.Damage.Mod.Lightning", "MOD_LIGHTNING");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Mod_BFG, "Arena.Damage.Mod.BFG", "MOD_BFG");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Mod_BFGSplash, "Arena.Damage.Mod.BFGSplash", "MOD_BFG_SPLASH");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Mod_Water, "Arena.Damage.Mod.Water", "MOD_WATER (drowning)");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Mod_Slime, "Arena.Damage.Mod.Slime", "MOD_SLIME");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Mod_Lava, "Arena.Damage.Mod.Lava", "MOD_LAVA");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Mod_Crush, "Arena.Damage.Mod.Crush", "MOD_CRUSH (mover)");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Mod_Telefrag, "Arena.Damage.Mod.Telefrag", "MOD_TELEFRAG (no armor, no protection)");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Mod_Falling, "Arena.Damage.Mod.Falling", "MOD_FALLING (no armor, no knockback)");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Mod_Suicide, "Arena.Damage.Mod.Suicide", "MOD_SUICIDE (-1 score)");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Mod_TriggerHurt, "Arena.Damage.Mod.TriggerHurt", "MOD_TRIGGER_HURT (no armor)");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Mod_Unknown, "Arena.Damage.Mod.Unknown", "MOD_UNKNOWN");

	// --- Gameplay messages (UI decoupling) ---
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Message_Elimination, "Arena.Message.Elimination", "Broadcast on kill: killer, victim, MOD.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Message_Pickup, "Arena.Message.Pickup", "Broadcast on item pickup.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Message_MatchPhase, "Arena.Message.MatchPhase", "Broadcast on match phase change (warmup/live/intermission).");

	// --- Gameplay cues ---
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(GameplayCue_Damage_HitConfirm, "GameplayCue.Arena.Damage.HitConfirm", "Attacker hit-confirm beep (Q3 EV_HIT).");
}
