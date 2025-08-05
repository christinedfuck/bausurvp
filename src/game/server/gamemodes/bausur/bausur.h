#ifndef GAME_SERVER_GAMEMODES_BAUSUR_BAUSUR_H  
#define GAME_SERVER_GAMEMODES_BAUSUR_BAUSUR_H  

#include <vector>  
#include <base/vmath.h>  
#include <iterator>

#include <game/server/instagib/extra_columns.h>

#include <game/server/gamemodes/vanilla/base_vanilla.h>
#include <game/mapitems.h>  
#include <game/layers.h>  
#include <engine/map.h>
#include <game/server/entities/heart.h>
#include <game/server/entities/shield.h>
#include <game/server/entities/teammate_beacon.h> 
#include <game/server/entities/downed_beacon.h> 
#include <game/server/entities/moneybag.h> 
#include <game/server/entities/car.h>
#include <game/server/entities/door.h>
#include <game/server/entities/supply_box.h>
#include <game/server/entities/bausur_landmine.h>
#include <game/server/entities/ddnet_pvp/vanilla_projectile.h>  
#include <game/server/entities/freeze_trap.h>
#include <game/server/entities/previewable_entity.h>



class CBausurColumns : public CExtraColumns
{
public:
	const char *CreateTable() override
	{
		return
#define MACRO_ADD_COLUMN(name, sql_name, sql_type, bind_type, default, merge_method) sql_name "  " sql_type "  DEFAULT " default ","
#include "sql_columns.h"
#undef MACRO_ADD_COLUMN
			;
	}

	const char *SelectColumns() override
	{
		return
#define MACRO_ADD_COLUMN(name, sql_name, sql_type, bind_type, default, merge_method) ", " sql_name
#include "sql_columns.h"
#undef MACRO_ADD_COLUMN
			;
	}

	const char *InsertColumns() override { return SelectColumns(); }

	const char *UpdateColumns() override
	{
		return
#define MACRO_ADD_COLUMN(name, sql_name, sql_type, bind_type, default, merge_method) ", " sql_name " = ? "
#include "sql_columns.h"
#undef MACRO_ADD_COLUMN
			;
	}

	const char *InsertValues() override
	{
		return
#define MACRO_ADD_COLUMN(name, sql_name, sql_type, bind_type, default, merge_method) ", ?"
#include "sql_columns.h"
#undef MACRO_ADD_COLUMN
			;
	}

	void InsertBindings(int *pOffset, IDbConnection *pSqlServer, const CSqlStatsPlayer *pStats) override
	{
#define MACRO_ADD_COLUMN(name, sql_name, sql_type, bind_type, default, merge_method) pSqlServer->Bind##bind_type((*pOffset)++, pStats->m_##name);
#include "sql_columns.h"
#undef MACRO_ADD_COLUMN
	}

	void UpdateBindings(int *pOffset, IDbConnection *pSqlServer, const CSqlStatsPlayer *pStats) override
	{
		InsertBindings(pOffset, pSqlServer, pStats);
	}

	void Dump(const CSqlStatsPlayer *pStats, const char *pSystem = "stats") const override
	{
#define MACRO_ADD_COLUMN(name, sql_name, sql_type, bind_type, default, merge_method) \
	dbg_msg(pSystem, "  %s: %d", sql_name, pStats->m_##name);
#include "sql_columns.h"
#undef MACRO_ADD_COLUMN
	}

	void MergeStats(CSqlStatsPlayer *pOutputStats, const CSqlStatsPlayer *pNewStats) override
	{
#define MACRO_ADD_COLUMN(name, sql_name, sql_type, bind_type, default, merge_method) \
	pOutputStats->m_##name = Merge##bind_type##merge_method(pOutputStats->m_##name, pNewStats->m_##name);
#include "sql_columns.h"
#undef MACRO_ADD_COLUMN
	}

	void ReadAndMergeStats(int *pOffset, IDbConnection *pSqlServer, CSqlStatsPlayer *pOutputStats, const CSqlStatsPlayer *pNewStats) override
	{
#define MACRO_ADD_COLUMN(name, sql_name, sql_type, bind_type, default, merge_method) \
	pOutputStats->m_##name = Merge##bind_type##merge_method(pSqlServer->Get##bind_type((*pOffset)++), pNewStats->m_##name);
#include "sql_columns.h"
#undef MACRO_ADD_COLUMN
	}
};

class CHeart; 
class CShield; 
class CTeammateBeacon;
class CDownedPlayerBeacon;
class CMoneyBag;
class CVanillaProjectile;
class CTurret;  



class CGameControllerBausur : public CGameControllerVanilla
{
public:
	CGameControllerBausur(class CGameContext *pGameServer);
	~CGameControllerBausur() override;
	void OnRoundStart() override;
	void Tick() override;
	//时间管理
	void BroadcastTimeStatus();
	int GetRemainingTimeInCurrentPhase();
	void OnRoundEnd() override;
	int GetCurrentDay() const { return m_CurrentDay; }
	//感染相关
	void OnCharacterSpawn(class CCharacter *pChr) override;
	int OnCharacterDeath(class CCharacter *pVictim, class CPlayer *pKiller, int Weapon) override;  
    bool OnCharacterTakeDamage(vec2 &Force, int &Dmg, int &From, int &Weapon, CCharacter &Character) override;   
    bool SkipDamage(int Dmg, int From, int Weapon, const CCharacter *pCharacter, bool &ApplyForce) override; 
	bool OnFireWeapon(CCharacter &Character, int &Weapon, vec2 &Direction, vec2 &MouseTarget, vec2 &ProjStartPos) override; 
	void SetInfectedSkin(CPlayer *pPlayer, bool IsBot = false);
	bool OnSkinChange7(protocol7::CNetMsg_Cl_SkinChange *pMsg, int ClientId) ;
	bool OnChangeInfoNetMessage(const CNetMsg_Cl_ChangeInfo *pMsg, int ClientId);
	bool IsInfected(int ClientId);  
    void InfectPlayer(int ClientId);  
    bool IsHuman(int ClientId);
	void OnPlayerDisconnect(CPlayer *pPlayer, const char *pReason) override;
    bool IsIPInfected(const NETADDR *pAddr);  
    void AddInfectedIP(const NETADDR *pAddr);  
    void RemoveInfectedIP(const NETADDR *pAddr);  
    void ClearInfectedIPs();  
	bool CanSpawn(int Team, vec2 *pOutPos, int DDTeam) override;
	int m_CurrentSpawningClientId = -1;  
	void ScanZombieSpawnTiles();  
	//倒地相关
	void SetPlayerDowned(int ClientId, vec2 Pos);
	void OnHammerHit(CPlayer *pPlayer, CPlayer *pTarget, vec2 &Force) override; 
	void DestroyHeartsForPlayer(int ClientId);  
	void CreateHeartsForPlayer(int ClientId, vec2 Pos);
	bool DestroyOneHeart(int ClientId); 
	void RevivePlayer(int ClientId);
	bool IsDowned(int ClientId); 
	//货币相关
	int m_aPlayerCoins[MAX_CLIENTS]; 
	void OnPlayerConnect(CPlayer *pPlayer);
	void AddCoins(int ClientId, int Amount); 
	int GetCoins(int ClientId); 
	//基地相关
	void ScanBaseTiles();
	const std::vector<vec2>& GetBasePositions() const { return m_vBasePositions; } 
    void CreateShieldsForBase(int BaseIndex, vec2 BaseCenter);  
    void UpdateAllShields();  
    void DestroyShieldsForBase(int BaseIndex);  
	int GetBaseCount() const { return (int)m_vBasePositions.size(); }
	void TeleportHumansFromDestroyedBase(int DestroyedBaseIndex);
	// 发动机管理相关函数  
	bool IsGeneratorBot(int ClientId);  
	int GetGeneratorIndexByClientId(int ClientId);  
	vec2 GetBasePosition(int Index);  
	void HandleGeneratorHit(int AttackerId, int GeneratorId);  
	void DamageGenerator(int GeneratorId, int Damage);  
	void HealGenerator(int GeneratorId, int Amount);  
	void UpdateGeneratorBotName(int GeneratorId, int Health);
	void OnGeneratorDestroyed(int GeneratorIndex, int GeneratorId); 
	int GetGeneratorHealth(int GeneratorIndex);      
	void MarkGeneratorBotDestroyed(int GeneratorIndex);  
	void ScatterShieldsFromBase(int BaseIndex);  
	void CheckAllGeneratorsDestroyed(); 
	// 发动机血量管理  
	std::vector<int> m_vGeneratorHealth;
	std::vector<bool> m_vGeneratorDestroyed; 
	bool IsGeneratorDestroyed(int GeneratorIndex);
	//商店相关
	bool IsPlayerInBaseRange(int ClientId);  
    void ShowShopToPlayer(int ClientId);  
    void ProcessItemPurchase(int ClientId, int ItemId);  
    void ApplyItemEffect(int ClientId, int ItemId);   
    void HandleBuyCommand(IConsole::IResult *pResult);
	//bot相关
	int GetDesiredZombieBotCount();  
	bool IsZombieBot(int ClientId);
	void SetCustomZombieBotCount(int Count) { m_CustomZombieBotCount = Count; }  
    void ResetZombieBotCount() { m_CustomZombieBotCount = -1; }  
    int GetCustomZombieBotCount() const { return m_CustomZombieBotCount; }
	//信标相关(已弃用)
	void UpdateTeammateBeacons();  
    void CreateBeaconsForPlayer(int ClientId);  
    void DestroyBeaconsForPlayer(int ClientId);  
    void DestroyAllBeacons();
	bool ForceNetworkClipping(const CEntity *pEntity, int SnappingClient, vec2 CheckPos) override;
	void UpdateDownedBeacons();  
	void CreateDownedBeaconsForPlayer(int ClientId);  
	void DestroyDownedBeaconsForPlayer(int ClientId);  
	void DestroyAllDownedBeacons();
	//钱袋相关
	void ScanMoneyBagTiles();  
	std::vector<vec2> m_vMoneyBagPositions;
	void ClearAllMoneyBags();  
	void SpawnRandomMoneyBags();   
	std::vector<CMoneyBag*> m_vpActiveMoneyBags;  
	//碰撞相关(已弃用)
	bool CanCollide(int ClientId1, int ClientId2);
	// 汽车相关函数  
	void ScanCarTiles();                      
	void CreateCarsAtPositions();             
	void DestroyAllCars();                    
	//投票相关
	void ShowVoteShopToPlayer(int ClientId);  
	void UpdateVoteShop();
	void AddShopItem(int ClientId, int ItemId, const char* pItemName, int Price);
	void HealPlayerHealth(int ClientId);  
	void HealPlayerArmor(int ClientId);
	bool m_aPlayerHasPortableShop[MAX_CLIENTS];
	//集束炸弹相关
	struct ClusterBombData  
	{  
		vec2 m_Pos;  
		int m_Owner;  
		int m_StartTick;  
		int m_ShotsRemaining;  
		int m_NextShotTick;  
	};  
	
	std::vector<ClusterBombData> m_vClusterBombs;  
	void LaunchClusterBomb(int ClientId);  
	void UpdateClusterBombs();  
	void FireClusterBombRound(vec2 CenterPos, int Owner);
	//遗迹boss召唤相关
	void ScanInteractiveShieldTiles();  
	void CreateInteractiveShieldsAtPositions();  
	void DestroyAllInteractiveShields();  
	std::vector<vec2> m_vInteractiveShieldPositions;  
	std::vector<class CInteractiveShield*> m_vpInteractiveShields;
	void CheckHammerHitShields(int ClientId, vec2 HammerPos);
	bool m_RelicBossAlreadySummoned = false;    
	int m_ShieldProximityCheckTick = 0;       
	void CheckPlayersNearShields();  
	//遗迹boss相关
	bool IsRelicBossBot(int ClientId);  
	int GetDesiredRelicBossBotCount();  
	bool m_RelicBossSpawned = false;  
	vec2 m_RelicBossSpawnPos;  
	int m_RelicBossHealth = 50;  
	int m_RelicBossClientId = -1;  
	std::vector<std::pair<int, int>> m_vRelicBossDamageStats; 
	void SpawnRelicBoss(vec2 SpawnPos);  
	void OnRelicBossDeath();  
	void AddRelicBossDamage(int ClientId, int Damage);
	// 物资箱相关  
	void ScanSupplyBoxTiles();  
	void CreateSupplyBoxesAtPositions();  
	void DestroyAllSupplyBoxes();  
	void UpdateSupplyBoxes();
	//投票商店相关
	int m_aPlayerWeaponLevels[MAX_CLIENTS][NUM_WEAPONS];  
	const char* GetLevelSymbol(int Level);  
	const char* GetNextLevelEffect(int WeaponType, int CurrentLevel);  
	int GetUpgradePrice(int WeaponType, int CurrentLevel);  
	void ProcessGrenadeUpgrade(int ClientId);  
	int GetPlayerWeaponLevel(int ClientId, int WeaponType);  
	void SetPlayerWeaponLevel(int ClientId, int WeaponType, int Level);
	enum EWeaponMode  
	{  
		WEAPON_MODE_NORMAL = 0,  
		WEAPON_MODE_BLACKHOLE = 1,
		WEAPON_MODE_LANDMINE = 2 ,
		WEAPON_MODE_DRAGONBREATH = 3 ,
	};  
	
	int m_aPlayerWeaponModes[MAX_CLIENTS][NUM_WEAPONS];   
	int m_aPlayerBranchLevels[MAX_CLIENTS][NUM_WEAPONS][4]; // 分支等级 [玩家][武器][分支]  
	
	
	int GetBlackholeAmmo(int Level);
	void SwitchToBlackholeMode(int ClientId);  
	void SwitchToNormalMode(int ClientId);  
	void ProcessBlackholeUpgrade(int ClientId);  
	int GetBlackholeUpgradePrice(int CurrentLevel);  
	const char* GetBlackholeNextLevelEffect(int CurrentLevel);
	bool FireBlackhole(CCharacter &Character, vec2 &Direction, vec2 &MouseTarget, vec2 &ProjStartPos);
	bool IsBlackholeMode(int ClientId);
	//地雷枪相关
	void SwitchToLandmineMode(int ClientId);  
	void ProcessLandmineUpgrade(int ClientId);  
	int GetLandmineUpgradePrice(int CurrentLevel);  
	const char* GetLandmineNextLevelEffect(int CurrentLevel);  
	bool FireLandmine(CCharacter &Character, vec2 &Direction, vec2 &MouseTarget, vec2 &ProjStartPos);  
	bool IsLandmineMode(int ClientId);  
	int GetMaxLandmines(int Level);
	std::vector<class CBausurLandmine*> m_vpPlayerLandmines[MAX_CLIENTS]; 
	void UpdateLandmineAmmo(int ClientId);
	//幽灵相关
	bool IsGhost(int ClientId);  
	void SetPlayerGhost(int ClientId);  
	void SetGhostSkin(CPlayer *pPlayer);
	void HandleGhostHammerHit(int GhostId, int TargetId);  
	bool IsGhostHammerOnCooldown(int ClientId);
	void SetGhostHammerCooldown(int ClientId);
	void SetPlayerSlowed(int ClientId, int Duration, float Factor);  
	bool IsPlayerSlowed(int ClientId);  
	void UpdateSlowedPlayers();
	void ReviveGhostPlayer(int ClientId);  
	void SavePlayerOriginalState(int ClientId);  
	void RestorePlayerOriginalSkin(int ClientId);  
	void ResetPlayerWeaponLevels(int ClientId);
	void TeleportPlayerToBase(int ClientId);
	void ProcessRevivePotionPurchase(int ClientId);  
	void ReviveGhostPlayerWithoutPenalty(int ClientId);
	void ProcessTotemPurchase(int ClientId);         
	void TriggerTotemEffect(int ClientId);             
	void UpdateTotemInvincibility();
	//霰弹枪相关
	void ProcessShotgunUpgrade(int ClientId);
	// 燃烧状态结构  
	struct BurnStatus    
	{    
		bool m_IsBurning;          
		int m_BurnStartTick;        
		int m_BurnDuration;          
		int m_LastDamageTick;        
		int m_SpreadCooldownTick;    
		int m_Owner;                
	};  
	
	BurnStatus m_aPlayerBurnStatus[MAX_CLIENTS]; 
	// 龙息弹相关函数  
	void SwitchToDragonBreathMode(int ClientId);  
	void ProcessDragonBreathUpgrade(int ClientId);  
	int GetDragonBreathUpgradePrice(int CurrentLevel);  
	const char* GetDragonBreathNextLevelEffect(int CurrentLevel);  
	bool FireDragonBreath(CCharacter &Character, vec2 &Direction, vec2 &MouseTarget, vec2 &ProjStartPos);  
	bool IsDragonBreathMode(int ClientId);  
	
	// 燃烧效果相关函数  
	void SetPlayerBurning(int ClientId, int Duration, int Owner);  
	void UpdateBurningPlayers();  
	void TrySpreadBurn(int BurningClientId, int TargetClientId, int Level);  
	bool CanSpreadBurn(int BurningClientId, int TargetClientId);  
	void CreateBurnEffect(vec2 Pos);
	void SwitchToShotgunNormalMode(int ClientId) ;
	//冰冻陷阱相关
	std::vector<class CFreezeTrap*> m_vpPlayerFreezeTraps[MAX_CLIENTS]; 
	void CreateFreezeTrap(int ClientId);   
	void DestroyPlayerFreezeTraps(int ClientId); 
	// 炮台管理相关  
	int m_aPlayerTurretCount[MAX_CLIENTS];           
	std::vector<CTurret*> m_vpPlayerTurrets[MAX_CLIENTS]; 
	static const int MAX_TURRETS_PER_PLAYER = 2;   
	
	// 炮台管理方法  
	void OnTurretPlaced(int ClientId, CTurret* pTurret);  
	void OnTurretDestroyed(int ClientId, CTurret* pTurret);  
	void CleanupDestroyedTurrets(int ClientId);  
	bool CanPlayerPlaceTurret(int ClientId);  
	void CreateTurretPreview(int ClientId);
	void ClearPlayerPreviewEntities(int ClientId);  
    void OnPreviewEntityDestroyed(int ClientId, CPreviewableEntity *pEntity);



private: 
    //时间管理
	int m_DayNightCycleTick;    
    bool m_IsDaytime;            
    int m_DayDuration;           
    int m_NightDuration;         
    int m_CurrentDay;    
	bool m_ReloadPending = false;  
    int m_ReloadDelayTick = 0;        
	//感染相关
	std::vector<NETADDR> m_vInfectedIPs; 
	int m_aNightDamageTick[MAX_CLIENTS]; 
	enum class EPlayerTeam  
    {  
        HUMAN,  //人类
        INFECTED, //感染
		DOWNED, //倒地
		GHOST     //幽灵
    }; 
    EPlayerTeam m_aPlayerTeams[MAX_CLIENTS]; 
	//倒地相关
	int m_aDownedTime[MAX_CLIENTS];        
    int m_aHeartsRemaining[MAX_CLIENTS];   
    vec2 m_aDownedPos[MAX_CLIENTS];        
	std::vector<CHeart*> m_vpHearts;
      
    static const int DOWNED_DURATION = 10 * 50;  
    static const int INITIAL_HEARTS = 4;        
	//货币相关  
    void ResetCoins(int ClientId);  
    int SnapPlayerScore(int SnappingClient, CPlayer *pPlayer, int DDRaceScore) override;  
	//基地相关
	std::vector<vec2> m_vBasePositions;
	std::vector<std::vector<CShield*>> m_vvBaseShields; 
    float m_ShieldRotationSpeed;
	//bot相关(已弃用)
	int m_CustomZombieBotCount = -1;
	//信标相关
	std::vector<CTeammateBeacon*> m_vpTeammateBeacons;  
    int m_BeaconUpdateTick;  
	std::vector<CDownedPlayerBeacon*> m_vpDownedBeacons;
	//载具相关
	std::vector<vec2> m_vCarPositions;        
	std::vector<CCar*> m_vpCars;     
	std::vector<vec2> m_avZombieSpawnPoints;        
	// 物资箱相关  
	std::vector<vec2> m_vSupplyBoxPositions;  
	std::vector<CSupplyBox*> m_vpSupplyBoxes;
	void CheckAllHumansInfected();
	bool m_GameEnded = false; 
	int m_GameStartTick = 0; 
	//幽灵相关
	int m_aGhostHammerCooldown[MAX_CLIENTS]; 
	bool m_aPlayerUsedRevivePotion[MAX_CLIENTS]; 
	char m_aPlayerOriginalSkin[MAX_CLIENTS][64]; 
	int m_aPlayerSlowedTime[MAX_CLIENTS];  
	float m_aPlayerSlowedFactor[MAX_CLIENTS]; 
	int m_aPlayerOriginalCoins[MAX_CLIENTS]; 
	// 不死图腾相关  
	bool m_aPlayerHasTotem[MAX_CLIENTS];         
	bool m_aPlayerUsedTotem[MAX_CLIENTS];        
	static const int TOTEM_PRICE = 500;                 
	bool m_aPlayerTotemInvincible[MAX_CLIENTS];    
	int m_aPlayerTotemInvincibleEnd[MAX_CLIENTS];  
	static const int TOTEM_INVINCIBLE_DURATION = 5 * 50; 
	//炮台
	std::vector<CPreviewableEntity*> m_vpPlayerPreviewEntities[MAX_CLIENTS];



};



#endif
