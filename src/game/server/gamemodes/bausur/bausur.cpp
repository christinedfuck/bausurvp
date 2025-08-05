#include <game/server/entities/character.h>
#include <game/server/entities/heart.h>
#include <game/server/entities/shield.h>
#include <game/server/player.h>
#include <game/server/entities/ddnet_pvp/vanilla_projectile.h>

#include "bausur.h"

#include <vector>  
#include <cmath>
#include <game/server/entities/laser.h>
#include <engine/shared/config.h>
#include <game/server/entities/downed_beacon.h>
#include <game/server/entities/moneybag.h>
#include <game/server/entities/interactive_shield.h>
#include <game/server/entities/supply_box.h>
#include <game/server/entities/bausur_blackhole.h>
#include <game/server/entities/ammo_box.h>  
#include <game/server/entities/turret.h> 
#include <game/server/entities/previewable_entity.h>


// 构造函数：初始化游戏控制器
CGameControllerBausur::CGameControllerBausur(class CGameContext *pGameServer) :
	CGameControllerVanilla(pGameServer)
{
	m_GameFlags = 0; // 设置游戏模式的标志
	m_pGameType = "bausur"; // 设置游戏模式的名称
	m_DefaultWeapon = WEAPON_GUN; // 设置默认武器

	// 初始化用于统计的数据库表
	m_pStatsTable = "bausur";
	m_pExtraColumns = new CBausurColumns(); 
	m_pSqlStats->SetExtraColumns(m_pExtraColumns);
	m_pSqlStats->CreateTable(m_pStatsTable);
    m_vGeneratorDestroyed.clear(); 
    m_vpDownedBeacons.clear();
    m_BeaconUpdateTick = 0; 
    for(int i = 0; i < MAX_CLIENTS; i++)  
    {  
        for(int j = 0; j < NUM_WEAPONS; j++)  
        {  
            m_aPlayerWeaponLevels[i][j] = 0;  
        }  
        m_aPlayerBurnStatus[i].m_IsBurning = false;  
        m_aPlayerBurnStatus[i].m_BurnStartTick = 0;  
        m_aPlayerBurnStatus[i].m_BurnDuration = 0;  
        m_aPlayerBurnStatus[i].m_LastDamageTick = 0;  
        m_aPlayerBurnStatus[i].m_SpreadCooldownTick = 0;  
        m_aPlayerBurnStatus[i].m_Owner = -1;  
        m_aPlayerTurretCount[i] = 0;  
        m_vpPlayerTurrets[i].clear(); 
    }
    for(int i = 0; i < MAX_CLIENTS; i++)    
    {    
        for(int j = 0; j < NUM_WEAPONS; j++)    
        {    
            m_aPlayerWeaponModes[i][j] = WEAPON_MODE_NORMAL;  // 默认为普通模式  

            for(int k = 0; k < 4; k++)  
            {  
                m_aPlayerBranchLevels[i][j][k] = 0;  // 所有分支等级初始为0  
            }  
        }    
        m_vpPlayerLandmines[i].clear(); 
    }
    
}

// 析构函数
CGameControllerBausur::~CGameControllerBausur(){
    m_vGeneratorDestroyed.clear();  
    m_vGeneratorHealth.clear();  
    DestroyAllBeacons();
    DestroyAllDownedBeacons();
    DestroyAllInteractiveShields();
    DestroyAllCars();
    DestroyAllSupplyBoxes();

}

// 回合开始时调用的函数
void CGameControllerBausur::OnRoundStart()
{
	CGameControllerVanilla::OnRoundStart(); // 调用基类的回合开始处理
	
	ScanBaseTiles(); // 扫描地图，找出所有基地的位置
    ScanZombieSpawnTiles();
    ScanMoneyBagTiles(); 
    if(!m_vMoneyBagPositions.empty()) // 只有在有位置时才生成  
    {  
        SpawnRandomMoneyBags(); // 初始生成钱袋  
    }
    ScanCarTiles();  // 扫描汽车位置  
    CreateCarsAtPositions(); // 创建汽车实体  
    ClearInfectedIPs();  
    m_vGeneratorHealth.clear();  
    m_vGeneratorDestroyed.clear();  
    for(int i = 0; i < (int)m_vBasePositions.size(); i++)  
    {  
        m_vGeneratorHealth.push_back(1000); // 初始血量 1000  
        m_vGeneratorDestroyed.push_back(false); // 初始未摧毁  
    }  
      
	// --- 时间管理系统初始化 ---
	m_DayDuration = 5 * 60 * Server()->TickSpeed();    // 5分钟白天  
    m_NightDuration = 3 * 60 * Server()->TickSpeed();  // 3分钟夜晚  
    m_DayNightCycleTick = 0;  // 重置日夜循环的计时器
    m_IsDaytime = true;       // 开始时是白天  
    m_CurrentDay = 1;         // 从第一天开始

	// --- 玩家状态初始化 ---
	for(int i = 0; i < MAX_CLIENTS; i++)
	{
		if(GameServer()->m_apPlayers[i])  
        {  
            m_aPlayerTeams[i] = EPlayerTeam::HUMAN;  
            m_aPlayerCoins[i] = 100;  
            m_aNightDamageTick[i] = 0;  
            m_aDownedTime[i] = 0;  
            m_aHeartsRemaining[i] = INITIAL_HEARTS;  
        }  
        else  
        {  
            // 未连接的槽位重置为默认状态  
            m_aPlayerTeams[i] = EPlayerTeam::HUMAN;  
            m_aPlayerCoins[i] = 0;  
            m_aNightDamageTick[i] = 0;  
            m_aDownedTime[i] = 0;  
            m_aHeartsRemaining[i] = 0;  
        } 
        m_aGhostHammerCooldown[i] = 0;  
        m_aPlayerUsedRevivePotion[i] = false;  
        str_copy(m_aPlayerOriginalSkin[i], "", sizeof(m_aPlayerOriginalSkin[i]));
        m_aPlayerSlowedTime[i] = 0;  
        m_aPlayerSlowedFactor[i] = 1.0f; // 默认正常速度
        m_aPlayerUsedRevivePotion[i] = false;  
        str_copy(m_aPlayerOriginalSkin[i], "", sizeof(m_aPlayerOriginalSkin[i]));  
        m_aPlayerOriginalCoins[i] = 100;
        m_aPlayerHasTotem[i] = false;  
        m_aPlayerUsedTotem[i] = false;  
        m_aPlayerTotemInvincible[i] = false;  
        m_aPlayerTotemInvincibleEnd[i] = 0; 
    }
    //信标初始化
    ScanInteractiveShieldTiles();      // 扫描交互式盾牌位置  
    CreateInteractiveShieldsAtPositions(); // 创建交互式盾牌实体
    DestroyAllBeacons();  
    DestroyAllDownedBeacons();
    ScanSupplyBoxTiles();  
    CreateSupplyBoxesAtPositions();
    m_BeaconUpdateTick = 0;  
    m_RelicBossAlreadySummoned = false;  
    m_RelicBossSpawned = false;  
    m_RelicBossClientId = -1;  
    m_RelicBossHealth =50;  
    m_vRelicBossDamageStats.clear();
    m_GameEnded = false;
    m_GameStartTick = Server()->Tick();    // 游戏开始时的tick  

}

// --- 玩家状态检查函数 ---

// 检查玩家是否为感染者
bool CGameControllerBausur::IsInfected(int ClientId)  
{  
    if(ClientId < 0 || ClientId >= MAX_CLIENTS)  
        return false; 
    return m_aPlayerTeams[ClientId] == EPlayerTeam::INFECTED;  
}  
  
// 检查玩家是否为人类
bool CGameControllerBausur::IsHuman(int ClientId)  
{  
    if(ClientId < 0 || ClientId >= MAX_CLIENTS)  
        return false; 
    return m_aPlayerTeams[ClientId] == EPlayerTeam::HUMAN;  
}

// 检查玩家是否处于倒地状态
bool CGameControllerBausur::IsDowned(int ClientId)  
{  
    if(ClientId < 0 || ClientId >= MAX_CLIENTS)  
        return false;  
    return m_aPlayerTeams[ClientId] == EPlayerTeam::DOWNED;  
}


// 每 tick（服务器的一帧）都会执行的函数，是游戏的核心逻辑
void CGameControllerBausur::Tick()
{
	CGameControllerVanilla::Tick(); // 调用基类的Tick函数
    if(m_ReloadPending && Server()->Tick() >= m_ReloadDelayTick)  
    {  
        m_ReloadPending = false;  
        GameServer()->Console()->ExecuteLineFlag("reload", CFGFLAG_SERVER, -1);  
        return; // 重载后直接返回，避免继续执行其他逻辑  
    }  
    if(Server()->Tick() % Server()->TickSpeed() == 0) // 每秒更新一次  
    {  
        UpdateVoteShop();  
    }
    //信标更新
    if(Server()->Tick() - m_BeaconUpdateTick >= Server()->TickSpeed())    
    {    
        UpdateTeammateBeacons();  
        UpdateDownedBeacons();  
        m_BeaconUpdateTick = Server()->Tick();    
    }
    if(Server()->Tick() - m_ShieldProximityCheckTick >= Server()->TickSpeed())  
    {  
        CheckPlayersNearShields();  
        m_ShieldProximityCheckTick = Server()->Tick();  
    }  
	// --- 日夜循环逻辑 --- 
	m_DayNightCycleTick++;  
      
    int CycleLength = m_DayDuration + m_NightDuration;  
    int CurrentCyclePosition = m_DayNightCycleTick % CycleLength;  
      
    bool WasDaytime = m_IsDaytime;  
    m_IsDaytime = CurrentCyclePosition < m_DayDuration; // 判断当前是白天还是黑夜
      
    UpdateAllShields(); // 更新所有基地护盾的位置
    UpdateSupplyBoxes();
	
    // 每秒广播一次时间状态
	if (m_DayNightCycleTick % (1 * Server()->TickSpeed()) == 0)
	{
		BroadcastTimeStatus();
	}

    // 当昼夜切换时
    if (WasDaytime != m_IsDaytime)  
    {  
        dbg_msg("bausur", "昼夜切换：从%s到%s", WasDaytime ? "白天" : "黑夜", m_IsDaytime ? "白天" : "黑夜");  
        for(int i = 0; i < MAX_CLIENTS; i++)  
        {  
            if(GameServer()->m_apPlayers[i] && IsGhost(i))  
            {  
                ReviveGhostPlayer(i);  
            }  
        }  
        
        
        // 如果从黑夜变为白天，天数增加  
        if (m_IsDaytime) {
            m_CurrentDay++;   
                if(m_CurrentDay > 3)
                {  
                    GameServer()->SendChat(-1, TEAM_ALL, "人类胜利！成功撑过了3天！");  
                    EndRound();  
                    return;  
                }  

            dbg_msg("bausur", "清理钱袋，当前数量：%d", (int)m_vpActiveMoneyBags.size());  
            ClearAllMoneyBags();  
            
            dbg_msg("bausur", "生成新钱袋，可用位置：%d", (int)m_vMoneyBagPositions.size());  
            if(!m_vMoneyBagPositions.empty())  
            {  
                SpawnRandomMoneyBags();  
            }  
        }
    }
    CheckAllHumansInfected();
    //bot感染
    for(int i = 0; i < MAX_CLIENTS; i++)    
    {    
        // 首先检查玩家是否存在  
        if(!GameServer()->m_apPlayers[i])  
            continue;  
            
        if(IsZombieBot(i) && !IsInfected(i))    
        {    
            InfectPlayer(i);    
        }    
        
        if(IsInfected(i))    
        {    
            // 再次检查玩家是否存在（因为InfectPlayer可能改变状态）  
            if(!GameServer()->m_apPlayers[i])  
                continue;  
                
            CCharacter *pChr = GameServer()->m_apPlayers[i]->GetCharacter();    
            if(pChr && pChr->IsAlive())    
            {    
                // 清空除锤子外的所有武器    
                for(int w = WEAPON_GUN; w < NUM_WEAPONS; w++)    
                {    
                    if(w != WEAPON_HAMMER)    
                    {    
                        pChr->GiveWeapon(w, true);    
                    }    
                }    
                // 确保当前武器是锤子    
                pChr->SetActiveWeapon(WEAPON_HAMMER);    
            }    
        }    
    }
      
    // --- 倒地玩家逻辑 ---
    for(int i = 0; i < MAX_CLIENTS; i++)  
    {  
        if(!GameServer()->m_apPlayers[i] || !IsDowned(i))  
            continue;  // 跳过非倒地玩家

        m_aDownedTime[i]--; // 倒地时间减少
        
        // 持续冰冻倒地玩家，并更新剩余时间
        if(CPlayer *pPlayer = GameServer()->m_apPlayers[i])  
        {  
            if(CCharacter *pChr = pPlayer->GetCharacter())  
            {  
                if(pChr->m_FreezeTime <= 0)  
                {  
                    int remainingSeconds = (m_aDownedTime[i] + Server()->TickSpeed() - 1) / Server()->TickSpeed();  
                    pChr->Freeze(remainingSeconds);  
                }  
            }  
        }
        
        // 如果倒地时间耗尽
// 如果倒地时间耗尽  
        if(m_aDownedTime[i] <= 0)    
        {    
            SetPlayerGhost(i); // 改为设置幽灵状态  
            DestroyHeartsForPlayer(i); // 清理救援爱心  
            GameServer()->SendChatTarget(i, "救援失败，你变成了幽灵！");    
                
            char aBuf[256];    
            str_format(aBuf, sizeof(aBuf), "%s 救援失败变成了幽灵！", Server()->ClientName(i));    
            GameServer()->SendPriorityBroadcast(aBuf, -1, 2, 2);   
        }
    }

    // --- 夜晚对基地外的玩家造成伤害 ---
    if(!m_IsDaytime) 
    {  
        for(int i = 0; i < MAX_CLIENTS; i++)  
        {  
            if(!GameServer()->m_apPlayers[i])  
                continue;  
                  
            CCharacter *pChr = GameServer()->m_apPlayers[i]->GetCharacter();  
            if(!pChr || !pChr->IsAlive())  
                continue;  
                  
            // 只对存活的人类扣血
            if(!IsHuman(i))  
                continue;  
                  
            // 检查玩家是否在任何一个基地范围内  
            bool InBaseRange = IsPlayerInBaseRange(i);
              
            // 如果不在基地范围内，则持续受到伤害
            if(!InBaseRange)  
            {  
                  
                if(Server()->Tick() - m_aNightDamageTick[i] >= Server()->TickSpeed())  // <<--- 使用 m_aNightDamageTick
                {  
                    const int NightDamage = 2; 
                    pChr->TakeDamage(vec2(0, 0), NightDamage, -1, WEAPON_WORLD);  
                    m_aNightDamageTick[i] = Server()->Tick();  // <<--- 使用 m_aNightDamageTick
                            
                    GameServer()->SendChatTarget(i, "夜晚很危险！快回到基地！");  
                }  
            }  
        }  
    }  
    UpdateClusterBombs(); 
    UpdateSlowedPlayers();
    UpdateTotemInvincibility();  
    UpdateBurningPlayers();  
}

// 获取当前阶段（白天或黑夜）的剩余时间（秒）
int CGameControllerBausur::GetRemainingTimeInCurrentPhase()
{
	int CycleTick = m_DayNightCycleTick % (m_DayDuration + m_NightDuration);
	float Sec;

	if (m_IsDaytime)
		Sec = (m_DayDuration - CycleTick) / (float)Server()->TickSpeed();
	else
		Sec = (m_NightDuration - (CycleTick - m_DayDuration)) / (float)Server()->TickSpeed();

	return (int)(Sec + 0.5f); // 四舍五入到最近的整数
}

// 向所有玩家广播当前的时间状态
void CGameControllerBausur::BroadcastTimeStatus()  
{  
    char aBuf[128];  
    int RemainingTime = GetRemainingTimeInCurrentPhase();
	int Min = RemainingTime / 60;
	int Sec = RemainingTime % 60;

	str_format(aBuf, sizeof(aBuf), "%s - 第%d天 - 剩余%d:%02d",
		m_IsDaytime ? "白昼" : "黑夜",
		m_CurrentDay,
		Min, Sec);
      
    // 使用SendPriorityBroadcast确保所有玩家都能看到
    GameServer()->SendPriorityBroadcast(aBuf, -1,1,1);
}

// 角色死亡时调用的函数
int CGameControllerBausur::OnCharacterDeath(class CCharacter *pVictim, class CPlayer *pKiller, int Weapon)  
{  
    if(!pVictim) return 0;
    CPlayer *pVictimPlayer = pVictim->GetPlayer();  
    if(!pVictimPlayer) return 0; 
    int VictimId = pVictim->GetPlayer()->GetCid();  
    int KillerId = pKiller ? pKiller->GetCid() : -1;  
      
    // 调用基类处理，例如处理重生计时器等
    CGameControllerVanilla::OnCharacterDeath(pVictim, pKiller, Weapon);  
      
    // 如果死亡的是人类（通常是自杀或环境伤害）
    if(IsHuman(VictimId))    
    {    
        SetPlayerGhost(VictimId); // 改为设置幽灵状态，而不是感染  
        GameServer()->SendChatTarget(VictimId, "你变成了幽灵！");    
        char aBuf[256];    
        str_format(aBuf, sizeof(aBuf), "%s 变成了幽灵！", Server()->ClientName(VictimId));    
        GameServer()->SendPriorityBroadcast(aBuf, -1, 2, 2);    
    }
    // 如果死亡的是感染者
    else if(IsInfected(VictimId))  
    {  
        // 如果击杀者是人类，给予金币奖励
        if(pKiller && pKiller != pVictim->GetPlayer() && IsHuman(KillerId))    
        {    
            // 获取被击杀者的速度  
            vec2 VictimVelocity = vec2(0, 0);  
            if(pVictim && pVictim->IsAlive())  
            {  
                VictimVelocity = pVictim->GetVel(); // 获取角色当前速度  
            }  
            
            // 创建击杀掉落钱袋，传入被击杀者的速度  
            new CMoneyBag(&GameServer()->m_World, pVictim->GetPos(), 15, KillerId, VictimVelocity);  
        }
    }  
    // 如果死亡的是倒地玩家（通常是救援时间耗尽）
    else if(IsDowned(VictimId))    
    {    
        SetPlayerGhost(VictimId); // 改为设置幽灵状态，而不是感染  
        DestroyHeartsForPlayer(VictimId); // 清理该玩家的救援爱心    
        GameServer()->SendChatTarget(VictimId, "救援失败，你变成了幽灵！");    
        char aBuf[256];    
        str_format(aBuf, sizeof(aBuf), "%s 救援失败变成了幽灵！", Server()->ClientName(VictimId));    
        GameServer()->SendPriorityBroadcast(aBuf, -1, 2, 2);    
    }
      
    return 0;  
}

// 判断是否应该跳过此次伤害
bool CGameControllerBausur::SkipDamage(int Dmg, int From, int Weapon, const CCharacter *pCharacter, bool &ApplyForce)  
{  
    ApplyForce = true;  
    if(!pCharacter) return false;
    const CPlayer *pPlayer = pCharacter->GetPlayer();  
    if(!pPlayer) return false; 
    int VictimId = pCharacter->GetPlayer()->GetCid(); 

    if(m_aPlayerTotemInvincible[VictimId])  
    {  
        return true; // 跳过所有伤害  
    }  

    if(IsGhost(VictimId))    
    {    
        // 幽灵完全免疫所有伤害  
        return true; // 跳过所有对幽灵的伤害  
    }  
    
    // 幽灵无法对其他玩家造成伤害（除了锤子的特殊效果）  
    if(From >= 0 && From < MAX_CLIENTS && IsGhost(From))    
    {    
        if(Weapon != WEAPON_HAMMER)  
        {  
            return true; // 幽灵只能使用锤子  
        }  
        // 锤子攻击不造成实际伤害，但保留力的作用以触发OnHammerHit  
        ApplyForce = true;  
        return true;  
    }

    if(IsRelicBossBot(VictimId))  
    {  
        if(From >= 0 && From < MAX_CLIENTS && IsHuman(From))  
        {  
            return false; // 不跳过伤害，允许人类攻击遗迹boss  
        }  
    }
    // 调用基类检查，例如无敌状态等
    if(CGameControllerVanilla::SkipDamage(Dmg, From, Weapon, pCharacter, ApplyForce))  
        return true;  



    if(From == -1 && Weapon == WEAPON_GRENADE)  
    {  
        int VictimId = pCharacter->GetPlayer()->GetCid();  
        if(IsHuman(VictimId))  
        {  
            return true; // 跳过对人类的伤害  
        }  
    }
    if(From >= 0 && From < MAX_CLIENTS && Weapon == WEAPON_GRENADE)  
    {  
        int VictimId = pCharacter->GetPlayer()->GetCid();  
        
        // 如果受害者是人类，跳过伤害  
        if(IsHuman(VictimId))  
        {  
            return true;  
        }  
        
        // 如果受害者是感染者，允许伤害  
        if(IsInfected(VictimId))  
        {  
            return false;  
        }  
    }
    if(From < 0 || From >= MAX_CLIENTS)  
        return false;  
           
    if(IsGeneratorBot(VictimId))  
    {  
        // 发动机不受伤害，但可以处理锤击事件  
        if(Weapon == WEAPON_HAMMER)  
        {  
            HandleGeneratorHit(From, VictimId);  
        }  
        Dmg = 0; // 不造成实际伤害  
        return true; // 跳过默认伤害处理  
    }  
    // --- 倒地玩家的特殊伤害规则 ---
    if(IsDowned(VictimId))  
    {  
        // 如果是人类用锤子攻击倒地玩家（救援行为）
        if(Weapon == WEAPON_HAMMER && IsHuman(From))  
        {  
            // 跳过实际伤害，但保留力的作用，以便触发OnHammerHit事件
            ApplyForce = true;  
            return true; 
        }  
        else  
        {  
            // 阻止所有其他来源对倒地玩家的伤害
            return true;  
        }  
    }  
      
    // --- 团队伤害规则 ---
    // 自己不能伤害自己
    if(From == VictimId)  
        return false;  
    
    // 同一阵营（同为人类或同为感染者）之间不能互相伤害
    if(IsInfected(From) == IsInfected(VictimId))  
        return true;  
          
    return false;  
}

// 将一个玩家变为感染者
void CGameControllerBausur::InfectPlayer(int ClientId)  
{  
    if(ClientId >= 0 && ClientId < MAX_CLIENTS)  
    {  
        m_aPlayerTeams[ClientId] = EPlayerTeam::INFECTED; // 改变玩家队伍状态
        const NETADDR *pAddr = Server()->ClientAddr(ClientId);  
        AddInfectedIP(pAddr);
          
        if(CPlayer *pPlayer = GameServer()->m_apPlayers[ClientId])  
        {  
            if(CCharacter *pChr = pPlayer->GetCharacter())  
            {  
                // --- 设置感染者的属性和外观 ---
                pChr->SetInvincible(false); // 确保不是无敌的
				pChr->GiveWeapon(WEAPON_HAMMER, false, -1); // 给予锤子
                pChr->GiveWeapon(WEAPON_GUN, true); // 移除枪
                pChr->SetActiveWeapon(WEAPON_HAMMER); // 切换到锤子
    			pChr->SetEmote(EMOTE_ANGRY, Server()->Tick() + Server()->TickSpeed()); // 设置愤怒表情
                SetInfectedSkin(pPlayer, IsZombieBot(ClientId));  // 设置感染者专属皮肤
                DestroyBeaconsForPlayer(ClientId);  
            }  
        }  
    }  
}  
  
// 角色重生时调用的函数
void CGameControllerBausur::OnCharacterSpawn(class CCharacter *pChr)  
{  
    if(!pChr) return;
    CGameControllerVanilla::OnCharacterSpawn(pChr);  
    CPlayer *pPlayer = pChr->GetPlayer();  
    if(!pPlayer) return;
    int ClientId = pChr->GetPlayer()->GetCid();  

    if(IsRelicBossBot(ClientId))  
    {  
        // 设置boss皮肤和颜色  
        str_copy(pChr->GetPlayer()->m_TeeInfos.m_aSkinName, "demonlimekitty",   
                 sizeof(pChr->GetPlayer()->m_TeeInfos.m_aSkinName));  
        pChr->GetPlayer()->m_TeeInfos.m_UseCustomColor = true;  
        pChr->GetPlayer()->m_TeeInfos.m_ColorBody = 255 << 8; // 绿色身体  
        pChr->GetPlayer()->m_TeeInfos.m_ColorFeet = 255; // 红色脚部  
          
        // 设置感染者状态  
        m_aPlayerTeams[ClientId] = EPlayerTeam::INFECTED;  
          
        // 给boss配置武器  
        pChr->GiveWeapon(WEAPON_HAMMER, false, -1);  
        pChr->GiveWeapon(WEAPON_GRENADE, false, -1);  
        pChr->GiveWeapon(WEAPON_SHOTGUN, false, -1);  
          
        // 设置3倍血量  
        pChr->IncreaseHealth(2000); // 默认100血量，增加2000变成3000  
          
        // 传送到召唤位置  
        pChr->SetPosition(m_RelicBossSpawnPos);
          
        // 记录boss的ClientId  
        m_RelicBossClientId = ClientId;  
          
        return;  
    } 

    UpdateTeammateBeacons();  
    if(m_vpDownedBeacons.size() > 0) {  
        UpdateDownedBeacons();  
    }
    // 根据玩家阵营设置不同的武器和状态
    if(IsInfected(ClientId))    
    {    
        // 感染者重生时，获得锤子并设置皮肤  
        pChr->GiveWeapon(WEAPON_HAMMER, false, -1);  
        pChr->SetActiveWeapon(WEAPON_HAMMER);   
        SetInfectedSkin(pChr->GetPlayer(), IsZombieBot(ClientId));   
    }    
    else if(IsGhost(ClientId))  // 新增幽灵状态处理  
    {    
        // 幽灵重生时，只获得锤子并设置幽灵皮肤  
        pChr->GiveWeapon(WEAPON_HAMMER, false, -1);  
        pChr->SetActiveWeapon(WEAPON_HAMMER);   
        SetGhostSkin(pChr->GetPlayer());   
    }    
    else    
    {    
        // 人类重生时，获得锤子和带10发子弹的枪  
        pChr->GiveWeapon(WEAPON_HAMMER, false, -1);  
        pChr->GiveWeapon(WEAPON_GUN, false, 10);  
        pChr->SetEmote(EMOTE_NORMAL, Server()->Tick() + Server()->TickSpeed());    
    } 
}

// --- 金币系统函数 ---

// 增加或减少玩家的金币
void CGameControllerBausur::AddCoins(int ClientId, int Amount)  
{  
    if(ClientId >= 0 && ClientId < MAX_CLIENTS)  
    {  
        m_aPlayerCoins[ClientId] += Amount;  
          
        char aBuf[64];  
        str_format(aBuf, sizeof(aBuf), "获得 %d 金币! 总计: %d", Amount, m_aPlayerCoins[ClientId]);  
        GameServer()->SendChatTarget(ClientId, aBuf); // 向玩家发送金币变化通知
    }  
}  
  
// 获取玩家当前的金币数量
int CGameControllerBausur::GetCoins(int ClientId)  
{  
    if(ClientId >= 0 && ClientId < MAX_CLIENTS)  
        return m_aPlayerCoins[ClientId];  
    return 0;  
}  
  
// 重置玩家金币
void CGameControllerBausur::ResetCoins(int ClientId)  
{  
    if(ClientId >= 0 && ClientId < MAX_CLIENTS)  
        m_aPlayerCoins[ClientId] = 0;  
}

// 自定义计分板显示内容
int CGameControllerBausur::SnapPlayerScore(int SnappingClient, CPlayer *pPlayer, int DDRaceScore)  
{  
    CPlayer *pSnapReceiver = GetPlayerOrNullptr(SnappingClient);  
    if(!pSnapReceiver)  
        return DDRaceScore;  
  
    // 如果客户端设置为显示金币，则计分板上显示金币数
    if(pSnapReceiver->m_DisplayScore == EDisplayScore::COINS)  
    {  
        return GetCoins(pPlayer->GetCid());  
    }  
      
    // 否则，使用基类的默认计分板行为
    return CGameControllerVanilla::SnapPlayerScore(SnappingClient, pPlayer, DDRaceScore);  
}

// 玩家连接时调用的函数
void CGameControllerBausur::OnPlayerConnect(CPlayer *pPlayer)    
{    
    CGameControllerVanilla::OnPlayerConnect(pPlayer);    
    int ClientId = pPlayer->GetCid();    
    m_aPlayerHasPortableShop[ClientId] = false;  
    ShowVoteShopToPlayer(ClientId);  
    m_vpPlayerLandmines[ClientId].clear();
  
    // 设置新玩家默认的计分板显示为金币  
    pPlayer->m_DisplayScore = EDisplayScore::COINS;    
        
    if(ClientId >= 0 && ClientId < MAX_CLIENTS)    
    {    
        const NETADDR *pAddr = Server()->ClientAddr(ClientId);    
            
        // 检查IP是否在感染列表中    
        if(IsIPInfected(pAddr))    
        {    
            // 如果IP已感染，直接设为感染状态    
            m_aPlayerTeams[ClientId] = EPlayerTeam::INFECTED;    
            GameServer()->SendChatTarget(ClientId, "检测到你之前已被感染，将继续被感染。哈哈哈。");    
        }    
        else    
        {    
            // 否则设为人类状态    
            m_aPlayerTeams[ClientId] = EPlayerTeam::HUMAN;    
        }    
            
        ResetCoins(ClientId);    
        AddCoins(ClientId, 100);   
        m_aPlayerCoins[ClientId] = 100;    
        m_aNightDamageTick[ClientId] = 0;    
        m_aDownedTime[ClientId] = 0;    
        m_aHeartsRemaining[ClientId] = INITIAL_HEARTS;    
        m_aPlayerHasTotem[ClientId] = false;  
        m_aPlayerUsedTotem[ClientId] = false;  
    }    
      
    // 初始化武器等级  
    for(int i = 0; i < NUM_WEAPONS; i++)    
    {    
        m_aPlayerWeaponLevels[ClientId][i] = 0;    
    }  
      
    // 初始化武器模式和分支等级  
    for(int j = 0; j < NUM_WEAPONS; j++)    
    {    
        m_aPlayerWeaponModes[ClientId][j] = WEAPON_MODE_NORMAL;  
        for(int k = 0; k < 4; k++)  
        {  
            m_aPlayerBranchLevels[ClientId][j][k] = 0;  
            //m_aPlayerWeaponAmmo[ClientId][j][k] = 0;  
        }  
    }  
    if(pPlayer->GetCharacter())  
    {  
        str_copy(m_aPlayerOriginalSkin[ClientId],   
                pPlayer->m_TeeInfos.m_aSkinName,   
                sizeof(m_aPlayerOriginalSkin[ClientId]));  
    }
    m_aPlayerSlowedTime[ClientId] = 0;  
    m_aPlayerSlowedFactor[ClientId] = 1.0f;
    SavePlayerOriginalState(ClientId);
}

// --- 皮肤管理函数 ---

// 强制设置玩家为感染者皮肤
void CGameControllerBausur::SetInfectedSkin(CPlayer *pPlayer, bool IsBot)  
{  
    if(!pPlayer) return;  
    CCharacter *pChr = pPlayer->GetCharacter();   
    if(!pChr) return;  
      
    // 根据是否为bot选择不同皮肤  
    if(IsBot)  
    {  
        str_copy(pChr->GetPlayer()->m_TeeInfos.m_aSkinName, "nersif", sizeof(pChr->GetPlayer()->m_TeeInfos.m_aSkinName));  
    }  
    else  
    {  
        str_copy(pChr->GetPlayer()->m_TeeInfos.m_aSkinName, "cammo", sizeof(pChr->GetPlayer()->m_TeeInfos.m_aSkinName));  
    }  
      
    pChr->GetPlayer()->m_TeeInfos.m_UseCustomColor = true;  
    pChr->GetPlayer()->m_TeeInfos.m_ColorBody = 255 << 8; // 绿色身体  
    pChr->GetPlayer()->m_TeeInfos.m_ColorFeet = 255 << 8; // 绿色脚  
}

// 拦截并处理客户端的皮肤更换请求 (协议7)
bool CGameControllerBausur::OnSkinChange7(protocol7::CNetMsg_Cl_SkinChange *pMsg, int ClientId)  
{  
    // 如果玩家是感染者，阻止他更换皮肤，并强制设回感染者皮肤
    if(IsInfected(ClientId))  
    {  
        CPlayer *pPlayer = GameServer()->m_apPlayers[ClientId];  
        if(pPlayer)  
        {  
            SetInfectedSkin(pPlayer, IsZombieBot(ClientId));  
        }  
        return true; // 返回true，消费此事件，阻止默认处理
    }  
      
    // 如果是人类，则允许更换皮肤
    return false;  
}  
  
// 拦截并处理客户端的信息变更请求 (包含皮肤)
bool CGameControllerBausur::OnChangeInfoNetMessage(const CNetMsg_Cl_ChangeInfo *pMsg, int ClientId)  
{  
    // 同样，如果玩家是感染者，阻止皮肤被更改
    if(IsInfected(ClientId))  
    {  
        CPlayer *pPlayer = GameServer()->m_apPlayers[ClientId];  
        if(pPlayer)  
        {  
            SetInfectedSkin(pPlayer, IsZombieBot(ClientId)); 
        }  
        return true; // 消费事件
    }  
      
    return false;  
}

// --- 基地和护盾系统 ---

// 扫描地图文件，找到所有标记为“基地”的图块 (TILE_BASE)
void CGameControllerBausur::ScanBaseTiles()  
{  
	dbg_msg("bausur", "正在扫描基地位置。。。");  
    CLayers *pLayers = GameServer()->Layers();  
    const CMapItemLayerTilemap *pTileMap = pLayers->GameLayer();  
    const CTile *pTiles = static_cast<CTile *>(pLayers->Map()->GetData(pTileMap->m_Data));  
      
    if(!pTileMap || !pTiles)  
    {  
        dbg_msg("bausur", "打不开地图文件哦。");  
        return;  
    }  
      
    m_vBasePositions.clear(); // 清空旧的基地位置
      
    // 遍历地图的每一个图块
    for(int y = 0; y < pTileMap->m_Height; y++)  
    {  
        for(int x = 0; x < pTileMap->m_Width; x++)  
        {  
            int Index = y * pTileMap->m_Width + x;  
            int TileIndex = pTiles[Index].m_Index;  
              
            // 如果图块索引是TILE_BASE
            if(TileIndex == TILE_BASE)  
            {  
                vec2 Position = vec2(x * 32.0f + 16.0f, y * 32.0f + 16.0f);  
                m_vBasePositions.push_back(Position); // 记录基地中心位置
                dbg_msg("bausur", "在 (%d, %d)处发现基地。 (%.1f, %.1f)", x, y, Position.x, Position.y);  
            }  
        }  
    }  
      
    dbg_msg("bausur", "总共发现 %d 处", (int)m_vBasePositions.size());  
    
    // 为每个基地创建护盾
    m_vvBaseShields.resize(m_vBasePositions.size());  
    m_ShieldRotationSpeed = 2.0f * pi / (10 * Server()->TickSpeed()); // 设定护盾10秒旋转一圈
      
    for(int i = 0; i < (int)m_vBasePositions.size(); i++)  
    {  
        CreateShieldsForBase(i, m_vBasePositions[i]);  
    }  
}

// 为指定索引的基地创建一圈护盾实体
void CGameControllerBausur::CreateShieldsForBase(int BaseIndex, vec2 BaseCenter)  
{  
    const int ShieldCount = 32;      // 16个盾牌组成一个圆形护盾
    const float Radius = 20 * 32.0f; // 护盾半径为10个图块宽度
      
    DestroyShieldsForBase(BaseIndex); // 创建前先清除旧的护盾
      
    for(int i = 0; i < ShieldCount; i++)  
    {  
        float InitialAngle = (i * 2.0f * pi) / ShieldCount;  
        CShield *pShield = new CShield(&GameServer()->m_World, BaseCenter, BaseIndex, InitialAngle);  
        m_vvBaseShields[BaseIndex].push_back(pShield);  
    }  
}  
  
// 更新所有护盾的位置，使其旋转
void CGameControllerBausur::UpdateAllShields()  
{  
    static float s_CurrentRotation = 0.0f;  
    s_CurrentRotation += m_ShieldRotationSpeed; // 更新旋转角度
      
    for(int baseIdx = 0; baseIdx < (int)m_vvBaseShields.size(); baseIdx++)  
    {  
        for(int shieldIdx = 0; shieldIdx < (int)m_vvBaseShields[baseIdx].size(); shieldIdx++)  
        {  
            CShield *pShield = m_vvBaseShields[baseIdx][shieldIdx];  
            if(pShield)  
            {  
                // 计算每个护盾的新角度并更新其位置
                float newAngle = s_CurrentRotation + (shieldIdx * 2.0f * pi) / m_vvBaseShields[baseIdx].size();  
                pShield->UpdatePosition(newAngle);  
            }  
        }  
    }  
}

// 销毁指定基地的所有护盾实体
void CGameControllerBausur::DestroyShieldsForBase(int BaseIndex)  
{  
    if(BaseIndex < 0 || BaseIndex >= (int)m_vvBaseShields.size())  
        return;  
          
    for(auto it = m_vvBaseShields[BaseIndex].begin(); it != m_vvBaseShields[BaseIndex].end(); )  
    {  
        CShield *pShield = *it;  
        if(pShield)  
        {  
            pShield->Reset(); // 标记为销毁
            it = m_vvBaseShields[BaseIndex].erase(it);  
        }  
        else  
        {  
            ++it;  
        }  
    }  
}

// --- 倒地与救援系统 ---

// 将玩家设置为倒地状态
void CGameControllerBausur::SetPlayerDowned(int ClientId, vec2 Pos)  
{  
    if(ClientId >= 0 && ClientId < MAX_CLIENTS)  
    {  
        m_aPlayerTeams[ClientId] = EPlayerTeam::DOWNED; // 设置队伍状态为倒地
        m_aDownedTime[ClientId] = DOWNED_DURATION;      // 设置倒地持续时间
        m_aHeartsRemaining[ClientId] = INITIAL_HEARTS;  // 设置需要救援的爱心数量
        m_aDownedPos[ClientId] = Pos;                   // 记录倒地位置
          
        CreateHeartsForPlayer(ClientId, Pos); // 在玩家周围创建爱心实体
          
        if(CPlayer *pPlayer = GameServer()->m_apPlayers[ClientId])  
        {  
            if(CCharacter *pChr = pPlayer->GetCharacter())  
            {  
                int freezeSeconds = DOWNED_DURATION / Server()->TickSpeed();  
                pChr->Freeze(freezeSeconds); // 将玩家冻结
                
                // 发送求救信息
                char aHelpMsg[256];  
                str_format(aHelpMsg, sizeof(aHelpMsg), "救命啊。我已经倒地。救救我救救我。");  
            	GameServer()->SendChat(ClientId, TEAM_ALL, aHelpMsg, -1);  
            }  
        }
    }  
}

// 为倒地玩家创建一圈爱心实体
void CGameControllerBausur::CreateHeartsForPlayer(int ClientId, vec2 Pos)  
{  
    DestroyHeartsForPlayer(ClientId); // 创建前先清除旧的爱心
      
    const float Radius = 64.0f; // 爱心环绕半径
    for(int i = 0; i < INITIAL_HEARTS; i++)  
    {  
        float Angle = (i * 2.0f * pi) / INITIAL_HEARTS;  
        vec2 HeartPos = Pos + vec2(cos(Angle) * Radius, sin(Angle) * Radius);  
          
        CHeart *pHeart = new CHeart(&GameServer()->m_World, HeartPos, ClientId, i);  
        m_vpHearts.push_back(pHeart);  
    }  
}

// 销毁指定玩家的一个爱心（被救援时）
bool CGameControllerBausur::DestroyOneHeart(int ClientId)    
{    
    for(int i = 0; i < (int)m_vpHearts.size(); i++)    
    {    
        CHeart *pHeart = m_vpHearts[i];    
        if(pHeart && pHeart->GetForClientId() == ClientId && !pHeart->IsDestroyed())    
        {    
            pHeart->Reset();    
            m_vpHearts.erase(m_vpHearts.begin() + i);    
            return true;    
        }    
    }    
    return false;    
}

// 销毁指定玩家的所有爱心实体
void CGameControllerBausur::DestroyHeartsForPlayer(int ClientId)    
{    
    if(ClientId < 0 || ClientId >= MAX_CLIENTS)    
        return;    
            
    // 使用索引循环，从后往前删除避免迭代器失效  
    for(int i = (int)m_vpHearts.size() - 1; i >= 0; i--)    
    {    
        CHeart* pHeart = m_vpHearts[i];  
        if(pHeart && pHeart->GetForClientId() == ClientId)    
        {    
            pHeart->Reset();    
            m_vpHearts.erase(m_vpHearts.begin() + i);    
        }    
    }    
}

// 当锤子击中目标时调用的函数
void CGameControllerBausur::OnHammerHit(CPlayer *pPlayer, CPlayer *pTarget, vec2 &Force)  
{  
    int PlayerId = pPlayer->GetCid();  
    int TargetId = pTarget->GetCid();  
    if(IsGeneratorBot(TargetId))  
    {  
        HandleGeneratorHit(PlayerId, TargetId);  
        return;  
    }  
    // 如果是人类锤击一个倒地的玩家（执行救援）
    if(IsHuman(PlayerId) && IsDowned(TargetId))  
    {  
        if(DestroyOneHeart(TargetId)) // 成功销毁一个爱心
        {  
            m_aHeartsRemaining[TargetId]--;  
              
            // 向救援者显示剩余爱心数量
            char aBuf[128];  
            str_format(aBuf, sizeof(aBuf), "剩余爱心: %d", m_aHeartsRemaining[TargetId]);  
            GameServer()->SendChatTarget(PlayerId, aBuf);  
              
            // 如果所有爱心都被销毁
            if(m_aHeartsRemaining[TargetId] <= 0)  
            {  
                RevivePlayer(TargetId); // 救援成功
            }  
        }  
    }  
    if(IsGhost(PlayerId))  
    {  
        // 检查冷却时间   
        
        // 更新冷却时间  
        m_aGhostHammerCooldown[PlayerId] = Server()->Tick();  
        
        // 对僵尸施加减速效果  
        if(IsInfected(TargetId))  
        {  
            if(CPlayer *pTargetPlayer = GameServer()->m_apPlayers[TargetId])  
            {  
                if(CCharacter *pTargetChr = pTargetPlayer->GetCharacter())  
                {  
                    // 使用新的减速系统：5秒，速度减半  
                    SetPlayerSlowed(TargetId, 5 * Server()->TickSpeed(), 0.5f);  
                    GameServer()->SendChatTarget(PlayerId, "成功减速僵尸！");  
                    GameServer()->SendChatTarget(TargetId, "被幽灵减速了！");  
                }  
            }  
        }
        // 对人类给予护盾  
        else if(IsHuman(TargetId))  
        {  
            if(CPlayer *pTargetPlayer = GameServer()->m_apPlayers[TargetId])  
            {  
                if(CCharacter *pTargetChr = pTargetPlayer->GetCharacter())  
                {  
                    // 给予少量护盾（5点）  
                    int CurrentArmor = pTargetChr->GetArmor();  
                    pTargetChr->SetArmor(minimum(10, CurrentArmor + 1));  
                    GameServer()->SendChatTarget(PlayerId, "成功给予队友护盾！");  
                    GameServer()->SendChatTarget(TargetId, "幽灵给了你护盾！");  
                }  
            }  
        }  
        return; // 幽灵锤击不触发其他逻辑  
    }
}  

// 救活一个倒地的玩家
void CGameControllerBausur::RevivePlayer(int ClientId)  
{  
    if(ClientId >= 0 && ClientId < MAX_CLIENTS && IsDowned(ClientId))  
    {  
        m_aPlayerTeams[ClientId] = EPlayerTeam::HUMAN; // 玩家队伍状态恢复为人类
        m_aDownedTime[ClientId] = 0;  
          
        if(CPlayer *pPlayer = GameServer()->m_apPlayers[ClientId])  
        {  
            if(CCharacter *pChr = pPlayer->GetCharacter())  
            {  
                pChr->UnFreeze(); // 解除冰冻
                pChr->SetInvincible(false); 
            }  
        }  
          
        GameServer()->SendChatTarget(ClientId, "你被救活了！");  
          
        char aBuf[256];  
        str_format(aBuf, sizeof(aBuf), "%s 被救活了！", Server()->ClientName(ClientId));  
        GameServer()->SendPriorityBroadcast(aBuf, -1, 2, 2);  
    }  
}

// 角色受到伤害时调用的函数
bool CGameControllerBausur::OnCharacterTakeDamage(vec2 &Force, int &Dmg, int &From, int &Weapon, CCharacter &Character)  
{  
    CPlayer *pVictimPlayer = Character.GetPlayer();  
    if(!pVictimPlayer) return false;
    int VictimId = Character.GetPlayer()->GetCid();  

    if(IsRelicBossBot(VictimId))  
    {  
        dbg_msg("relic_boss", "Boss受到伤害！From: %d, Dmg: %d, 当前血量: %d", From, Dmg, m_RelicBossHealth);  
          
        if(From >= 0 && From < MAX_CLIENTS && IsHuman(From))  
        {  
            // 强制设置伤害值，绕过SkipDamage的限制  
            int ActualDamage = 0;  
            if(Weapon == WEAPON_HAMMER) ActualDamage = 3;  
            else if(Weapon == WEAPON_GUN) ActualDamage = 1;  
            else if(Weapon == WEAPON_SHOTGUN) ActualDamage = 1;  
            else if(Weapon == WEAPON_GRENADE) ActualDamage = 6;  
            else if(Weapon == WEAPON_LASER) ActualDamage = 5;  
              
            AddRelicBossDamage(From, ActualDamage);  
              
            int OldHealth = m_RelicBossHealth;  
            m_RelicBossHealth = maximum(0, m_RelicBossHealth - ActualDamage);  
              
            dbg_msg("relic_boss", "人类攻击Boss！实际伤害: %d, 血量从 %d 变为 %d", ActualDamage, OldHealth, m_RelicBossHealth);  
              

            if(m_RelicBossHealth > 0)  
            {  
                // 保持角色血量不为0，防止自动死亡  
                Character.SetHealth(10);  
                Character.SetArmor(10);  
                return true; // 跳过默认死亡处理  
            }  
            else  
            {  
                // 只有当自定义血量归零时才允许死亡  
                dbg_msg("relic_boss", "Boss死亡！触发死亡逻辑");  
                OnRelicBossDeath();  
                Character.Die(From, Weapon, true);  
                return true;  
            }  
        }  
        else if(IsGeneratorBot(From))  
        {  
            dbg_msg("relic_boss", "基地Bot攻击Boss！原始伤害: %d", Dmg);  
            int ActualDamage = minimum(50, 50); // 限制基地bot伤害为50  
            m_RelicBossHealth = maximum(0, m_RelicBossHealth - ActualDamage);  
            dbg_msg("relic_boss", "基地Bot伤害限制为: %d，Boss血量: %d", ActualDamage, m_RelicBossHealth);  
              
            if(m_RelicBossHealth <= 0)  
            {  
                OnRelicBossDeath();  
                Character.Die(From, Weapon, true);  
                return true;  
            }  
            else  
            {  
                Character.SetHealth(10);  
                Character.SetArmor(10);  
                return true;  
            }  
        }  
    }  
    if(Character.Health() - Dmg <= 0 && IsHuman(VictimId))  
    {  
        // 检查玩家是否拥有未使用的不死图腾  
        if(m_aPlayerHasTotem[VictimId] && !m_aPlayerUsedTotem[VictimId])  
        {  
            // 触发不死图腾效果  
            TriggerTotemEffect(VictimId);  
            
            // 阻止死亡，设置满血满盾  
            Dmg = 0; // 取消伤害  
            Character.SetHealth(10); // 满血  
            Character.SetArmor(10);  // 满盾  
            
            return true; // 跳过后续伤害处理  
        }  
    }
        
    // 检查这次伤害是否会导致人类玩家死亡
    if(Character.Health() - Dmg <= 0 && IsHuman(VictimId))
    {  
        CPlayer *pKiller = GetPlayerOrNullptr(From);
        // 如果伤害来自感染者
        if(pKiller && pKiller != Character.GetPlayer() && IsInfected(From))  
        {  
            // 阻止本次死亡，改为将玩家设置为倒地状态
            Dmg = Character.Health() - 1; // 伤害值调整为刚好剩下1点血
            SetPlayerDowned(VictimId, Character.GetPos());  
              
            GameServer()->SendChatTarget(VictimId, "你倒地了！等待队友救援...");  
              
            char aBuf[256];  
            str_format(aBuf, sizeof(aBuf), "%s 倒地了！快去救援！", Server()->ClientName(VictimId));  
            GameServer()->SendPriorityBroadcast(aBuf, -1, 2, 2);  
              
            AddCoins(From, 5); // 击倒人类奖励感染者5金币
        }  
    }  
    if(Weapon == WEAPON_SHOTGUN && From >= 0 && From < MAX_CLIENTS)  
    {  
        CGameControllerBausur* pController = (CGameControllerBausur*)GameServer()->m_pController;  
        if(pController)  
        {  
            int ShotgunLevel = pController->GetPlayerWeaponLevel(From, WEAPON_SHOTGUN);  
            if(ShotgunLevel >= 2)  
            {  
                // Lv2: 伤害翻倍，Lv3: 伤害三倍  
                int Multiplier = (ShotgunLevel == 2) ? 2 : (ShotgunLevel >= 3) ? 3 : 1;  
                Dmg *= Multiplier;  
            }  
        }  
    }
      
    // 调用基类处理，实际应用伤害
    return CGameControllerVanilla::OnCharacterTakeDamage(Force, Dmg, From, Weapon, Character);  
}


// --- 商店系统 ---

// 检查玩家是否在基地范围内
bool CGameControllerBausur::IsPlayerInBaseRange(int ClientId)    
{    
    if(!GameServer()->m_apPlayers[ClientId])    
        return false;    
            
    CCharacter *pChr = GameServer()->m_apPlayers[ClientId]->GetCharacter();    
    if(!pChr)    
        return false;    
            
    const float BaseRadius = 20 * 32.0f; // 基地半径为20个图块  
        
    for(int i = 0; i < (int)m_vBasePositions.size(); i++)    
    {    
        // 检查基地是否已被摧毁  
        if(IsGeneratorDestroyed(i))  
            continue;  
              
        const vec2 &BasePos = m_vBasePositions[i];  
        float Distance = distance(pChr->GetPos(), BasePos);    
        if(Distance <= BaseRadius)    
            return true;    
    }    
        
    return false;    
}

// 向玩家发送商店菜单 (MOTD)
void CGameControllerBausur::ShowShopToPlayer(int ClientId)  
{  
    char aShopMotd[2048];  
    str_copy(aShopMotd, "=== 基地商店 ===\\n\\n", sizeof(aShopMotd));  
      
    char aBuf[256];  
    str_format(aBuf, sizeof(aBuf), "你的金币: %d\\n\\n", GetCoins(ClientId));  
    str_append(aShopMotd, aBuf, sizeof(aShopMotd));  
      
    // 商品列表
    str_append(aShopMotd, "商品列表:\\n", sizeof(aShopMotd));  
    str_append(aShopMotd, "1. 生命药水 (+5 HP) - 50金币\\n", sizeof(aShopMotd));  
    str_append(aShopMotd, "2. 护甲 (+5 Armor) - 30金币\\n", sizeof(aShopMotd));  
    str_append(aShopMotd, "3. 弹药补给 (+10 Ammo) - 20金币\\n", sizeof(aShopMotd));  
    str_append(aShopMotd, "\\n使用 /buy [编号] 购买物品", sizeof(aShopMotd));  
      
    GameServer()->SendMOTD(ClientId, aShopMotd);  
}

// 处理玩家输入的 /buy 命令
void CGameControllerBausur::HandleBuyCommand(IConsole::IResult *pResult)    
{    
    int ClientId = pResult->m_ClientId;    
        
    // 只有人类才能使用商店  
    if(!IsHuman(ClientId))    
    {    
        GameServer()->SendChatTarget(ClientId, "只有人类可以使用商店！");    
        return;    
    }    
        
    // 必须在基地范围内或拥有便携式购买站才能使用商店  
    if(!IsPlayerInBaseRange(ClientId) && !m_aPlayerHasPortableShop[ClientId])    
    {    
        GameServer()->SendChatTarget(ClientId, "你必须在基地范围内或拥有便携式购买站才能使用商店！");    
        return;    
    }    
        
 
    if(pResult->NumArguments() > 0)    
    {    
        int ItemId = pResult->GetInteger(0);    
        ProcessItemPurchase(ClientId, ItemId);    
    }    
    else  
    {    
        ShowShopToPlayer(ClientId);    
    }    
}


void CGameControllerBausur::ProcessItemPurchase(int ClientId, int ItemId)      
{      
    CPlayer *pPlayer = GameServer()->m_apPlayers[ClientId];      
    if(!pPlayer) return;      
    CCharacter *pChr = pPlayer->GetCharacter();      
    if(!pChr) return;      
        
    // 检查是否在基地范围内或拥有便携式购买站    
    if(!IsPlayerInBaseRange(ClientId) && !m_aPlayerHasPortableShop[ClientId])    
    {    
        GameServer()->SendChatTarget(ClientId, "你必须在基地范围内或拥有便携式购买站才能购买！");    
        return;    
    }    
          
    int Price = 0;      
    const char *pItemName = "";     
          
    // 根据物品ID确定价格和名称    
    switch(ItemId)      
    {      
        case 1:     
            Price = 200;      
            pItemName = "便携式购买站";      
            break;    
        case 2:    
            Price = 150;    
            pItemName = "集束炸弹";    
            break;  
        case 4: // 弹药箱空投  
            Price = 100;  
            pItemName = "弹药箱空投";  
            break;  
        case 5: // 不死图腾  
            Price = TOTEM_PRICE; // 500  
            pItemName = "不死图腾";  
            // 添加限购检查  
            if(m_aPlayerHasTotem[ClientId])  
            {  
                GameServer()->SendChatTarget(ClientId, "每人每局只能购买一个不死图腾！");  
                return;  
            }  
            break;
        case 6: // 冰冻陷阱  
            Price = 200;  
            pItemName = "冰冻陷阱";  
            break;
        case 7: // 炮台  
            Price = 300;  
            pItemName = "自动炮台";  
            // 检查数量限制  
            if(!CanPlayerPlaceTurret(ClientId))  
            {  
                char aBuf[128];  
                str_format(aBuf, sizeof(aBuf), "炮台数量已达上限！当前: %d/%d",   
                    m_aPlayerTurretCount[ClientId], MAX_TURRETS_PER_PLAYER);  
                GameServer()->SendChatTarget(ClientId, aBuf);  
                return;  
            }  
            break;
        default:      
            GameServer()->SendChatTarget(ClientId, "无效的物品编号！");      
            return;      
    }     
          
    // 检查金币是否足够    
    if(GetCoins(ClientId) < Price)      
    {      
        char aBuf[128];      
        str_format(aBuf, sizeof(aBuf), "金币不足！需要 %d 金币", Price);      
        GameServer()->SendChatTarget(ClientId, aBuf);      
        return;      
    }      
          
    // 扣除金币并给予物品效果    
    AddCoins(ClientId, -Price);      
    ApplyItemEffect(ClientId, ItemId);      
          
    char aBuf[128];      
    str_format(aBuf, sizeof(aBuf), "成功购买 %s！花费 %d 金币", pItemName, Price);      
    GameServer()->SendChatTarget(ClientId, aBuf);      
}

// 应用购买的物品效果
void CGameControllerBausur::ApplyItemEffect(int ClientId, int ItemId)      
{      
    CPlayer *pPlayer = GameServer()->m_apPlayers[ClientId];      
    if(!pPlayer) return;      
    CCharacter *pChr = pPlayer->GetCharacter();      
    if(!pChr) return;      
          
    switch(ItemId)      
    {      
        case 1: // 便携式购买站    
            m_aPlayerHasPortableShop[ClientId] = true;    
            GameServer()->SendChatTarget(ClientId, "你现在可以在任何地方使用商店了！");    
            break;    
        case 2: // 集束炸弹    
            LaunchClusterBomb(ClientId);    
            GameServer()->SendChatTarget(ClientId, "集束炸弹已发射！1秒后爆炸");    
            break;  
        case 4: // 弹药箱空投  
        {  
            vec2 PlayerPos = pChr->GetPos();  
            vec2 SpawnPos = vec2(PlayerPos.x + (rand() % 200 - 100), PlayerPos.y - 1000); // 从-300改为-600，增加高度  
            vec2 TargetPos = vec2(PlayerPos.x + (rand() % 100 - 50), PlayerPos.y);  
              
            new CAmmoBox(&GameServer()->m_World, SpawnPos, TargetPos);  
              
            GameServer()->SendChatTarget(ClientId, "弹药箱空投已呼叫！请等待降落。");  
            GameServer()->CreateSound(PlayerPos, SOUND_PICKUP_ARMOR);  
            break;  
        }  
        case 5: // 不死图腾  
            ProcessTotemPurchase(ClientId);  
            break;
        case 6: // 冰冻陷阱  

            DestroyPlayerFreezeTraps(ClientId);  

            CreateFreezeTrap(ClientId);  
            GameServer()->SendChatTarget(ClientId, "冰冻陷阱已放置！之前的陷阱已被替换");  
            break;
        case 7: // 炮台  
            CreateTurretPreview(ClientId);  
            GameServer()->SendChatTarget(ClientId, "炮台预览已激活！移动鼠标选择位置，左键确认放置。");  
            break;
    }    
}

int CGameControllerBausur::GetDesiredZombieBotCount()  
{  
    if(m_CustomZombieBotCount >= 0)  
        return m_CustomZombieBotCount;  
    // 根据白天/夜晚调整僵尸bot数量  
    if(m_IsDaytime)  
        return 2;  //测试僵尸
    else  
        return 20; 
}  
  
bool CGameControllerBausur::IsZombieBot(int ClientId)  
{  
    if(ClientId < 0 || ClientId >= MAX_CLIENTS)  
        return false;  
      
    return Server()->IsZombieBot(ClientId);  
}

bool CGameControllerBausur::IsGeneratorBot(int ClientId)  
{  
    if(ClientId < 0 || ClientId >= MAX_CLIENTS)  
        return false;  
      
    // 通过服务器端标志判断，而不是名字  
    return Server()->IsGeneratorBot(ClientId);  
}  
int CGameControllerBausur::GetGeneratorIndexByClientId(int ClientId)  
{  
    // 根据 ClientId 计算发动机索引  
       return (Server()->MaxClients() - 20) - ClientId;
}  

vec2 CGameControllerBausur::GetBasePosition(int Index)  
{  
    if(Index >= 0 && Index < (int)m_vBasePositions.size())  
        return m_vBasePositions[Index];  
    return vec2(0, 0);  
}  

void CGameControllerBausur::HandleGeneratorHit(int AttackerId, int GeneratorId)  
{  
    int GeneratorIndex = GetGeneratorIndexByClientId(GeneratorId);  
    if(GeneratorIndex < 0 || GeneratorIndex >= (int)m_vGeneratorHealth.size())  
        return;  
      
    if(IsInfected(AttackerId))  
    {  
        // 感染者攻击发动机，造成伤害  
        DamageGenerator(GeneratorId, 20);  
    }  
    else if(IsHuman(AttackerId))  
    {  
        // 人类修复发动机  
        HealGenerator(GeneratorId, 10);  
        if(GetCoins(GeneratorId) >= 100)  
        {  
            AddCoins(GeneratorId, -100);  // 从基地bot扣除100金币  
            AddCoins(AttackerId, 100);    // 给玩家增加100金币  
        }  

    }  
}  

void CGameControllerBausur::DamageGenerator(int GeneratorId, int Damage)
{
	int GeneratorIndex = GetGeneratorIndexByClientId(GeneratorId);
	if(GeneratorIndex < 0 || GeneratorIndex >= (int)m_vGeneratorHealth.size())
		return;

	// 减少发动机血量
	m_vGeneratorHealth[GeneratorIndex] = maximum(0, m_vGeneratorHealth[GeneratorIndex] - Damage);

	// 通知服务器更新名称（需要在服务器端实现）
	UpdateGeneratorBotName(GeneratorId, m_vGeneratorHealth[GeneratorIndex]);

	// 广播伤害信息
	char aBuf[128];
	str_format(aBuf, sizeof(aBuf), "发动机受到攻击！剩余血量: %d/1000", m_vGeneratorHealth[GeneratorIndex]);
	GameServer()->SendPriorityBroadcast(aBuf, -1, 3, 2);

	// 检查发动机是否被摧毁
	if(m_vGeneratorHealth[GeneratorIndex] <= 0)
	{
		OnGeneratorDestroyed(GeneratorIndex, GeneratorId);  
	}
}

void CGameControllerBausur::OnGeneratorDestroyed(int GeneratorIndex, int GeneratorId)    
{    
    if(GeneratorIndex < 0 || GeneratorIndex >= (int)m_vBasePositions.size())  
        return;  
    TeleportHumansFromDestroyedBase(GeneratorIndex);  
    // 先标记发动机为已摧毁  
    MarkGeneratorBotDestroyed(GeneratorIndex);  
      
    vec2 GeneratorPos = m_vBasePositions[GeneratorIndex];  
      
    // 让发动机实体自杀  
    if(CPlayer *pGeneratorPlayer = GameServer()->m_apPlayers[GeneratorId])  
    {  
        if(CCharacter *pGeneratorChar = pGeneratorPlayer->GetCharacter())  
        {  
            pGeneratorChar->Die(GeneratorId, WEAPON_SELF, false);  
        }  
    }  
      
    // 创建爆炸效果  
    const int ExplosionRadius = 20; // 20格半径  
    const float TileSize = 32.0f;   // 每格32像素  
      
    for(int x = -ExplosionRadius; x <= ExplosionRadius; x++)  
    {  
        for(int y = -ExplosionRadius; y <= ExplosionRadius; y++)  
        {  
            // 计算距离，只在圆形范围内爆炸  
            float Distance = sqrt(x * x + y * y);  
            if(Distance <= ExplosionRadius)  
            {  
                vec2 ExplosionPos = GeneratorPos + vec2(x * TileSize, y * TileSize);  
                  
                // 创建立即爆炸的榴弹  
                GameServer()->CreateExplosion(ExplosionPos, -1, WEAPON_GRENADE, false, -1,   
                                             CClientMask().set(), CClientMask().set());  
            }  
        }  
    }  
      
    // 让盾牌沿切线方向飞出  
    ScatterShieldsFromBase(GeneratorIndex);  
    DestroyShieldsForBase(GeneratorIndex); 
      
    char aBuf[256];    
    str_format(aBuf, sizeof(aBuf), "基地 %d 的发动机被摧毁了！", GeneratorIndex + 1);    
    GameServer()->SendPriorityBroadcast(aBuf, -1, 3, 3);    
      
    // 检查游戏结束条件  
    CheckAllGeneratorsDestroyed();  
}

int CGameControllerBausur::GetGeneratorHealth(int GeneratorIndex)  
{  
    if(GeneratorIndex >= 0 && GeneratorIndex < (int)m_vGeneratorHealth.size())  
        return m_vGeneratorHealth[GeneratorIndex];  
    return 0;  
}  

void CGameControllerBausur::UpdateGeneratorBotName(int GeneratorId, int Health)  
{  

}

void CGameControllerBausur::HealGenerator(int GeneratorId, int Amount)  
{  
    int GeneratorIndex = GetGeneratorIndexByClientId(GeneratorId);  
    if(GeneratorIndex < 0 || GeneratorIndex >= (int)m_vGeneratorHealth.size())  
        return;  
      
    // 增加发动机血量，但不超过最大值  
    m_vGeneratorHealth[GeneratorIndex] = minimum(1000, m_vGeneratorHealth[GeneratorIndex] + Amount);  
      
    // 广播修复信息  
    char aBuf[128];  
    str_format(aBuf, sizeof(aBuf), "发动机已修复！当前血量: %d/1000", m_vGeneratorHealth[GeneratorIndex]);  
    GameServer()->SendPriorityBroadcast(aBuf, -1, 3, 1);  
}

bool CGameControllerBausur::OnFireWeapon(CCharacter &Character, int &Weapon, vec2 &Direction, vec2 &MouseTarget, vec2 &ProjStartPos)        
{        
    int ClientId = Character.GetPlayer()->GetCid();  
      
    // 如果是发动机 bot 开火        
    if(Server()->IsGeneratorBot(ClientId))        
    {        
        if(Weapon == WEAPON_LASER)        
        {        
            // 创建激光      
            float LaserReach = GameServer()->Tuning()->m_LaserReach;      
                  
            new CLaser(      
                Character.GameWorld(),      
                ProjStartPos,      
                Direction,      
                LaserReach,      
                ClientId,      
                WEAPON_LASER      
            );      
                  
            GameServer()->CreateSound(Character.GetPos(), SOUND_LASER_FIRE, Character.TeamMask());      
            return true; // 阻止默认武器处理        
        }        
    }       
      
    // 处理锤子特殊逻辑（仅限人类玩家）  
    if(Weapon == WEAPON_HAMMER && IsHuman(ClientId))  
    {  
        // 锤击盾牌逻辑  
        CheckHammerHitShields(ClientId, ProjStartPos);  
          
        // 弹药箱交互逻辑（添加人类验证）  
        CEntity *apAmmoBoxes[64];  
        int AmmoBoxNum = GameServer()->m_World.FindEntities(ProjStartPos, Character.GetProximityRadius() * 0.5f,  
            apAmmoBoxes, 64, CGameWorld::ENTTYPE_LASER);  
          
        for(int i = 0; i < AmmoBoxNum; i++)  
        {  
            CAmmoBox *pAmmoBox = dynamic_cast<CAmmoBox*>(apAmmoBoxes[i]);  
            if(pAmmoBox && pAmmoBox->CanBeUsed())  
            {  
                float Distance = distance(ProjStartPos, pAmmoBox->m_Pos);  
                if(Distance <= 48.0f) // 弹药箱范围内  
                {  
                    pAmmoBox->OnHammerHit(ClientId);  
                    break; // 只处理最近的一个弹药箱  
                }  
            }  
        }  
    }  
        
    if(Weapon == WEAPON_GRENADE)      
    {      
        int GrenadeMode = m_aPlayerWeaponModes[ClientId][WEAPON_GRENADE];    
            
        // 检查是否为黑洞枪模式    
        if(GrenadeMode == WEAPON_MODE_BLACKHOLE)    
        {    
            // 检查弹药    
            if(Character.GetWeaponAmmo(WEAPON_GRENADE) <= 0)    
                return false; // 没有弹药，不发射    
                  
            // 使用黑洞枪逻辑    
            bool fired = FireBlackhole(Character, Direction, MouseTarget, ProjStartPos);    
            return fired; // 返回true阻止默认处理    
        }   
        else if(GrenadeMode == WEAPON_MODE_LANDMINE)  
        {  
           
            bool fired = FireLandmine(Character, Direction, MouseTarget, ProjStartPos);  
            return fired;  
        } 
        else    
        {    
            // 原有榴弹炮逻辑    
            int GrenadeLevel = m_aPlayerWeaponLevels[ClientId][WEAPON_GRENADE];      
                
            if(GrenadeLevel >= 2) // Lv2或Lv3：额外创建两个散射榴弹      
            {      
                // 只创建左右两个散射榴弹，中间的由默认逻辑处理      
                for(int i = -1; i <= 1; i += 2) // 只有-1和1，跳过0      
                {      
                    vec2 SpreadDirection = Direction;      
                    float Angle = atan2(Direction.y, Direction.x) + i * 0.4f; // 约23度间隔      
                    SpreadDirection = vec2(cos(Angle), sin(Angle));      
                        
                    int Lifetime = (int)(Server()->TickSpeed() * GameServer()->Tuning()->m_GrenadeLifetime);      
                        
                    new CProjectile(      
                        Character.GameWorld(),      
                        WEAPON_GRENADE,      
                        ClientId,      
                        ProjStartPos,      
                        SpreadDirection,      
                        Lifetime,      
                        false,      
                        true,      
                        SOUND_GRENADE_EXPLODE,      
                        MouseTarget      
                    );      
                }      
            }      
        }    
    }  
    if(Weapon == WEAPON_SHOTGUN)  
    {  
        int ClientId = Character.GetPlayer()->GetCid();  
        int ShotgunLevel = m_aPlayerWeaponLevels[ClientId][WEAPON_SHOTGUN];  
        int ShotgunMode = m_aPlayerWeaponModes[ClientId][WEAPON_SHOTGUN];  // 新增模式检测      
        if(ShotgunMode == WEAPON_MODE_DRAGONBREATH)  
        {  
            // 检查弹药  
            if(Character.GetWeaponAmmo(WEAPON_SHOTGUN) <= 0)  
                return false;  
                
            // 使用龙息弹逻辑  
            bool fired = FireDragonBreath(Character, Direction, MouseTarget, ProjStartPos);  
            return fired; // 返回true阻止默认处理  
        }  
        if(ShotgunLevel >= 1) // 只有升级后才使用自定义弹丸系统  
        {  
 
            if(Character.GetWeaponAmmo(WEAPON_SHOTGUN) <= 0)  
                return false;  
                

            Character.SetWeaponAmmo(WEAPON_SHOTGUN, Character.GetWeaponAmmo(WEAPON_SHOTGUN) - 1);  
            
            // 创建弹丸  
            int ShotSpread = 2;  
            for(int i = -ShotSpread; i <= ShotSpread; ++i)  
            {  
                float Spreading[] = {-0.185f, -0.070f, 0, 0.070f, 0.185f};  
                float Angle = angle(Direction);  
                Angle += Spreading[i + 2];  
                float v = 1 - (absolute(i) / (float)ShotSpread);  
                float Speed = mix((float)GameServer()->Tuning()->m_ShotgunSpeeddiff, 1.0f, v);  
                
          
                int ProjectileCount = (ShotgunLevel >= 2) ? 2 : 1; // Lv2+ 弹丸数量翻倍  
                for(int j = 0; j < ProjectileCount; j++)  
                {  
                    new CVanillaProjectile(  
                        Character.GameWorld(),  
                        WEAPON_SHOTGUN,  
                        ClientId,  
                        ProjStartPos,  
                        direction(Angle) * Speed,  
                        (int)(Server()->TickSpeed() * GameServer()->Tuning()->m_ShotgunLifetime),  
                        false, false, -1,  
                        vec2(cosf(Angle), sinf(Angle)) * Speed  
                    );  
                }  
            }  
            
            // 手动设置冷却时间  
            float FireDelay = GameServer()->Tuning()->m_ShotgunFireDelay;  
            if(ShotgunLevel >= 3) // Lv3: 射速+50% (冷却-50%)  
            {  
                FireDelay = FireDelay / 2.0f;  
            }  
            Character.SetReloadTimer((int)(FireDelay * Server()->TickSpeed() / 1000.0f));  
            
            GameServer()->CreateSound(Character.m_Pos, SOUND_SHOTGUN_FIRE);  
            return true; 
        }  
    } 
            
    return CGameControllerVanilla::OnFireWeapon(Character, Weapon, Direction, MouseTarget, ProjStartPos);        
}

void CGameControllerBausur::MarkGeneratorBotDestroyed(int GeneratorIndex)  
{  
    if(GeneratorIndex >= 0 && GeneratorIndex < (int)m_vGeneratorDestroyed.size())  
    {  
        m_vGeneratorDestroyed[GeneratorIndex] = true;  
    }  
}  
  
bool CGameControllerBausur::IsGeneratorDestroyed(int GeneratorIndex)  
{  
    if(GeneratorIndex >= 0 && GeneratorIndex < (int)m_vGeneratorDestroyed.size())  
        return m_vGeneratorDestroyed[GeneratorIndex];  
    return false;  
}

void CGameControllerBausur::ScatterShieldsFromBase(int BaseIndex)  
{  
    if(BaseIndex < 0 || BaseIndex >= (int)m_vvBaseShields.size())  
        return;  
          
    for(int i = 0; i < (int)m_vvBaseShields[BaseIndex].size(); i++)  
    {  
        CShield *pShield = m_vvBaseShields[BaseIndex][i];  
        if(!pShield)  
            continue;  
              
        vec2 ShieldPos = pShield->GetPos();  
        vec2 BaseCenter = m_vBasePositions[BaseIndex];  
          

        vec2 RadialDir = normalize(ShieldPos - BaseCenter);  
          

        vec2 TangentDir = vec2(-RadialDir.y, RadialDir.x); 
          

        new CProjectile(&GameServer()->m_World,  
                       WEAPON_SHOTGUN,    
                       -1,               
                       ShieldPos,          
                       TangentDir,         
                       3 * Server()->TickSpeed(), 
                       false,          
                       false,            
                       SOUND_GRENADE_EXPLODE, 
                       TangentDir);       
    }  
}  
  
void CGameControllerBausur::CheckAllGeneratorsDestroyed()  
{  
    bool AllDestroyed = true;  
    for(int Health : m_vGeneratorHealth)  
    {  
        if(Health > 0)  
        {  
            AllDestroyed = false;  
            break;  
        }  
    }  
      
    if(AllDestroyed)  
    {  
        GameServer()->SendChat(-1, TEAM_ALL, "所有发动机被摧毁！感染者胜利！");  
        // 触发游戏结束逻辑  
        EndRound();  
    }  
}

void CGameControllerBausur::OnPlayerDisconnect(CPlayer *pPlayer, const char *pReason)  
{  
    int ClientId = pPlayer->GetCid();  
    if(ClientId >= 0 && ClientId < MAX_CLIENTS)  
    {  
        DestroyHeartsForPlayer(ClientId); 
        // 清理玩家状态  
        m_aPlayerTeams[ClientId] = EPlayerTeam::HUMAN; // 重置为人类状态  
        m_aPlayerCoins[ClientId] = 100; // 重置金币  
        m_aNightDamageTick[ClientId] = 0; // 重置夜晚伤害计时  
        m_aDownedTime[ClientId] = 0; // 重置倒地时间  
        m_aHeartsRemaining[ClientId] = INITIAL_HEARTS; // 重置心数  
        m_aGhostHammerCooldown[ClientId] = 0;  
        m_aPlayerUsedRevivePotion[ClientId] = false;  
        str_copy(m_aPlayerOriginalSkin[ClientId], "", sizeof(m_aPlayerOriginalSkin[ClientId])); 
        m_aPlayerSlowedTime[ClientId] = 0;  
        m_aPlayerSlowedFactor[ClientId] = 1.0f;
        m_aPlayerUsedRevivePotion[ClientId] = false;  
        str_copy(m_aPlayerOriginalSkin[ClientId], "", sizeof(m_aPlayerOriginalSkin[ClientId]));  
        m_aPlayerOriginalCoins[ClientId] = 100;
        // 清理该玩家的心形实体  
        DestroyHeartsForPlayer(ClientId);  
        DestroyBeaconsForPlayer(ClientId);
        DestroyDownedBeaconsForPlayer(ClientId);
        DestroyPlayerFreezeTraps(ClientId);  
        for(int i = 0; i < NUM_WEAPONS; i++)  
        {  
            m_aPlayerWeaponLevels[ClientId][i] = 0;  
        }
        for(auto pLandmine : m_vpPlayerLandmines[ClientId])  
        {  
            if(pLandmine)  
                pLandmine->Reset();  
        }  
        m_vpPlayerLandmines[ClientId].clear(); 
        for(auto pTurret : m_vpPlayerTurrets[ClientId])  
        {  
            if(pTurret)  
                pTurret->Reset();  
        }  
        m_vpPlayerTurrets[ClientId].clear();  
        m_aPlayerTurretCount[ClientId] = 0;
    }  
      
    CGameControllerVanilla::OnPlayerDisconnect(pPlayer, pReason);  
}

bool CGameControllerBausur::IsIPInfected(const NETADDR *pAddr)  
{  
    if(!pAddr) return false;  
      
    for(const NETADDR &InfectedAddr : m_vInfectedIPs)  
    {  
        if(net_addr_comp_noport(&InfectedAddr, pAddr) == 0)  
            return true;  
    }  
    return false;  
}  
  
void CGameControllerBausur::AddInfectedIP(const NETADDR *pAddr)  
{  
    if(!pAddr || IsIPInfected(pAddr)) return;  
      
    m_vInfectedIPs.push_back(*pAddr);  
}  
  
void CGameControllerBausur::RemoveInfectedIP(const NETADDR *pAddr)  
{  
    if(!pAddr) return;  
      
    for(auto it = m_vInfectedIPs.begin(); it != m_vInfectedIPs.end(); ++it)  
    {  
        if(net_addr_comp_noport(&(*it), pAddr) == 0)  
        {  
            m_vInfectedIPs.erase(it);  
            break;  
        }  
    }  
}  
  
void CGameControllerBausur::ClearInfectedIPs()  
{  
    m_vInfectedIPs.clear();  
}


void CGameControllerBausur::OnRoundEnd()
{

    CGameControllerVanilla::OnRoundEnd();    
      
 
    m_vpHearts.clear(); 
    m_vpTeammateBeacons.clear();
    m_vpDownedBeacons.clear();

	m_ReloadPending = true;
	m_ReloadDelayTick = Server()->Tick() + Server()->TickSpeed() * 3;
}

void CGameControllerBausur::DestroyAllBeacons()    
{    

    m_vpTeammateBeacons.clear();  
}

void CGameControllerBausur::UpdateTeammateBeacons()    
{    
    //如果想要启用信标请注释下行(有bug)
    return;

    for(int i = (int)m_vpTeammateBeacons.size() - 1; i >= 0; i--)      
    {      
        CTeammateBeacon* pBeacon = m_vpTeammateBeacons[i];  
          
        // 首先检查指针是否有效  
        if(!pBeacon)  
        {  
            m_vpTeammateBeacons.erase(m_vpTeammateBeacons.begin() + i);  
            continue;  
        }  
          
        // 检查对象是否已被标记为销毁  
        if(pBeacon->IsMarkedForDestroy())  
        {  
            m_vpTeammateBeacons.erase(m_vpTeammateBeacons.begin() + i);  
            continue;  
        }  
          
  
        int OwnerClientId = pBeacon->GetOwnerClientId();  
        int TargetClientId = pBeacon->GetTargetClientId();  
          
        // 检查客户端ID是否有效  
        if(OwnerClientId < 0 || OwnerClientId >= MAX_CLIENTS ||  
           TargetClientId < 0 || TargetClientId >= MAX_CLIENTS)  
        {  
            pBeacon->Reset();  
            m_vpTeammateBeacons.erase(m_vpTeammateBeacons.begin() + i);  
            continue;  
        }  
          
        // 检查玩家是否存在且仍为人类  
        if(!GameServer()->m_apPlayers[OwnerClientId] ||  
           !GameServer()->m_apPlayers[TargetClientId] ||  
           !IsHuman(OwnerClientId) || !IsHuman(TargetClientId))  
        {  
            pBeacon->Reset();  
            m_vpTeammateBeacons.erase(m_vpTeammateBeacons.begin() + i);  
        }  
    }  
      
    // 为需要信标的玩家创建新信标  
    for(int i = 0; i < MAX_CLIENTS; i++)    
    {    
        if(IsHuman(i) && !IsGeneratorBot(i) && GameServer()->m_apPlayers[i])  
        {  
            CCharacter *pChar = GameServer()->m_apPlayers[i]->GetCharacter();  
            if(pChar && pChar->IsAlive())  
            {  
                bool HasValidBeacon = false;  
                for(CTeammateBeacon* pBeacon : m_vpTeammateBeacons)  
                {  
                    if(pBeacon && !pBeacon->IsMarkedForDestroy() &&   
                       pBeacon->GetOwnerClientId() == i)  
                    {  
                        HasValidBeacon = true;  
                        break;  
                    }  
                }  
                  
                if(!HasValidBeacon)  
                {  
                    CreateBeaconsForPlayer(i);  
                }  
            }  
        }  
    }  
}

void CGameControllerBausur::CreateBeaconsForPlayer(int ClientId)    
{    
    CCharacter *pChar = GameServer()->m_apPlayers[ClientId]->GetCharacter();    
    if(!pChar)    
        return;    
        
    vec2 PlayerPos = pChar->GetPos();    
    float BeaconRadius = 80.0f;  
      
    // 统计存活的人类队友和倒地玩家  
    std::vector<int> AliveTeammates;    
    std::vector<int> DownedPlayers;  
      
    for(int i = 0; i < MAX_CLIENTS; i++)    
    {    
        if(i == ClientId) // 排除自己    
            continue;    
                
        if(!GameServer()->m_apPlayers[i])    
            continue;    
          
        // 统计人类队友  
        if(IsHuman(i) && !IsGeneratorBot(i))    
        {    
            CCharacter *pTeammate = GameServer()->m_apPlayers[i]->GetCharacter();    
            if(pTeammate && pTeammate->IsAlive())    
            {    
                AliveTeammates.push_back(i);    
            }    
        }  
          
        // 统计倒地玩家  
        if(IsDowned(i))  
        {  
            CCharacter *pDownedChar = GameServer()->m_apPlayers[i]->GetCharacter();  
            if(pDownedChar && pDownedChar->IsAlive())  
            {  
                DownedPlayers.push_back(i);  
            }  
        }  
    }    
      
    int TotalBeacons = AliveTeammates.size() + DownedPlayers.size();  
    if(TotalBeacons == 0)  
        return;  
      
    int BeaconIndex = 0;  
      
    // 为队友创建信标  
    for(int teammate : AliveTeammates)  
    {  
        float Angle = (2.0f * pi * BeaconIndex) / TotalBeacons;    
        CTeammateBeacon *pBeacon = new CTeammateBeacon(    
            &GameServer()->m_World,    
            PlayerPos,    
            BeaconRadius,    
            Angle,    
            teammate,  
            ClientId  
        );    
        m_vpTeammateBeacons.push_back(pBeacon);  
        BeaconIndex++;  
    }  
      
    // 为倒地玩家创建信标  
    for(int downedPlayer : DownedPlayers)  
    {  
        float Angle = (2.0f * pi * BeaconIndex) / TotalBeacons;    
        CDownedPlayerBeacon *pBeacon = new CDownedPlayerBeacon(    
            &GameServer()->m_World,    
            PlayerPos,    
            BeaconRadius,    
            Angle,    
            downedPlayer,  
            ClientId  
        );    
        m_vpDownedBeacons.push_back(pBeacon);  
        BeaconIndex++;  
    }  
}

void CGameControllerBausur::DestroyBeaconsForPlayer(int ClientId)    
{    

    for(int i = (int)m_vpTeammateBeacons.size() - 1; i >= 0; i--)    
    {    
        CTeammateBeacon* pBeacon = m_vpTeammateBeacons[i];    
          
        // 添加空指针检查和有效性检查  
        if(!pBeacon)  
        {  
            m_vpTeammateBeacons.erase(m_vpTeammateBeacons.begin() + i);  
            continue;  
        }  
          
        // 检查对象是否已被标记为销毁  
        if(pBeacon->IsMarkedForDestroy())  
        {  
            m_vpTeammateBeacons.erase(m_vpTeammateBeacons.begin() + i);  
            continue;  
        }  
          
        // 只有在对象有效时才调用方法  
        if(pBeacon->GetOwnerClientId() == ClientId ||   
           pBeacon->GetTargetClientId() == ClientId)    
        {    
            pBeacon->Reset();    
            m_vpTeammateBeacons.erase(m_vpTeammateBeacons.begin() + i);    
        }    
    }    
}

bool CGameControllerBausur::ForceNetworkClipping(const CEntity *pEntity, int SnappingClient, vec2 CheckPos)    
{    
   
    const CTeammateBeacon *pBeacon = dynamic_cast<const CTeammateBeacon*>(pEntity);    
    if(pBeacon)    
    {    
   
        return false;    
    }    
      

    const CMoneyBag *pMoneyBag = dynamic_cast<const CMoneyBag*>(pEntity);  
    if(pMoneyBag)  
    {  

        CPlayer *pPlayer = GameServer()->m_apPlayers[SnappingClient];  
        if(pPlayer && pPlayer->GetCharacter())  
        {  
            
            float Distance = distance(CheckPos, pPlayer->GetCharacter()->GetPos());  
            if(Distance > 800.0f)  
                return true;  
        }  
    }  
        
    // 对于其他实体，使用基类的默认裁剪逻辑    
    return CGameControllerVanilla::ForceNetworkClipping(pEntity, SnappingClient, CheckPos);    
}

void CGameControllerBausur::UpdateDownedBeacons()  
{  
    //如果想要启用信标请注释下行(有bug)
    return;

    for(int i = (int)m_vpDownedBeacons.size() - 1; i >= 0; i--)      
    {      
        CDownedPlayerBeacon* pBeacon = m_vpDownedBeacons[i];  
          
        if(!pBeacon)  
        {  
            m_vpDownedBeacons.erase(m_vpDownedBeacons.begin() + i);  
            continue;  
        }  
          
        if(pBeacon->IsMarkedForDestroy())  
        {  
            m_vpDownedBeacons.erase(m_vpDownedBeacons.begin() + i);  
            continue;  
        }  
          
        int OwnerClientId = pBeacon->GetOwnerClientId();  
        int DownedClientId = pBeacon->GetDownedClientId();  
          
        if(OwnerClientId < 0 || OwnerClientId >= MAX_CLIENTS ||  
           DownedClientId < 0 || DownedClientId >= MAX_CLIENTS)  
        {  
            pBeacon->Reset();  
            m_vpDownedBeacons.erase(m_vpDownedBeacons.begin() + i);  
            continue;  
        }  
          
        if(!GameServer()->m_apPlayers[OwnerClientId] ||  
           !GameServer()->m_apPlayers[DownedClientId] ||  
           !IsHuman(OwnerClientId) || !IsDowned(DownedClientId))  
        {  
            pBeacon->Reset();  
            m_vpDownedBeacons.erase(m_vpDownedBeacons.begin() + i);  
        }  
    }  
      
    // 为需要倒地信标的玩家创建新信标  
    for(int i = 0; i < MAX_CLIENTS; i++)    
    {    
        if(IsHuman(i) && !IsGeneratorBot(i) && GameServer()->m_apPlayers[i])  
        {  
            CCharacter *pChar = GameServer()->m_apPlayers[i]->GetCharacter();  
            if(pChar && pChar->IsAlive())  
            {  
                bool HasValidBeacon = false;  
                for(CDownedPlayerBeacon* pBeacon : m_vpDownedBeacons)  
                {  
                    if(pBeacon && !pBeacon->IsMarkedForDestroy() &&   
                       pBeacon->GetOwnerClientId() == i)  
                    {  
                        HasValidBeacon = true;  
                        break;  
                    }  
                }  
                  
                if(!HasValidBeacon)  
                {  
                    CreateDownedBeaconsForPlayer(i);  
                }  
            }  
        }  
    }  
}  
  
void CGameControllerBausur::CreateDownedBeaconsForPlayer(int ClientId)  
{  

}  
  
void CGameControllerBausur::DestroyDownedBeaconsForPlayer(int ClientId)  
{  
    for(int i = (int)m_vpDownedBeacons.size() - 1; i >= 0; i--)      
    {      
        CDownedPlayerBeacon* pBeacon = m_vpDownedBeacons[i];      
            
        if(!pBeacon)    
        {    
            m_vpDownedBeacons.erase(m_vpDownedBeacons.begin() + i);    
            continue;    
        }    
            
        if(pBeacon->IsMarkedForDestroy())    
        {    
            m_vpDownedBeacons.erase(m_vpDownedBeacons.begin() + i);    
            continue;    
        }    
            
        if(pBeacon->GetOwnerClientId() == ClientId ||     
           pBeacon->GetDownedClientId() == ClientId)      
        {      
            pBeacon->Reset();      
            m_vpDownedBeacons.erase(m_vpDownedBeacons.begin() + i);      
        }      
    }  
}  
  
void CGameControllerBausur::DestroyAllDownedBeacons()  
{  
    m_vpDownedBeacons.clear();  
}

void CGameControllerBausur::ScanMoneyBagTiles()
{

	CLayers *pLayers = GameServer()->Layers();
	const CMapItemLayerTilemap *pTileMap = pLayers->GameLayer();
	const CTile *pTiles = static_cast<CTile *>(pLayers->Map()->GetData(pTileMap->m_Data));

	if(!pTileMap || !pTiles)
	{

		return;
	}

	m_vMoneyBagPositions.clear();

	for(int y = 0; y < pTileMap->m_Height; y++)
	{
		for(int x = 0; x < pTileMap->m_Width; x++)
		{
			int Index = y * pTileMap->m_Width + x;
			int TileIndex = pTiles[Index].m_Index;

			if(TileIndex == TILE_MONEY_BAG)
			{
				vec2 Position = vec2(x * 32.0f + 16.0f, y * 32.0f + 16.0f);
				m_vMoneyBagPositions.push_back(Position);

			}
		}
	}


}

void CGameControllerBausur::ClearAllMoneyBags()  
{  

    m_vpActiveMoneyBags.clear();  
      

}

void CGameControllerBausur::SpawnRandomMoneyBags()  
{  
    if(m_vMoneyBagPositions.empty())  
    {  
        dbg_msg("bausur", "警告：没有找到钱袋位置tile");  
        return;  
    }  
      
    // 随机选择一半位置  
    int SpawnCount = m_vMoneyBagPositions.size() / 2;  
    if(SpawnCount == 0)  
        SpawnCount = 1;  
      
 
    SpawnCount = std::min(SpawnCount, (int)m_vMoneyBagPositions.size());  
      

    std::vector<int> Indices;  
    for(int i = 0; i < (int)m_vMoneyBagPositions.size(); i++)  
    {  
        Indices.push_back(i);  
    }  
      
  
    for(int i = 0; i < (int)Indices.size() && i < SpawnCount * 2; i++)  
    {  
        int RandomIndex = rand() % Indices.size();  
        if(RandomIndex < (int)Indices.size()) 
        {  
            std::swap(Indices[i], Indices[RandomIndex]);  
        }  
    }  
      

    for(int i = 0; i < SpawnCount && i < (int)Indices.size(); i++)  
    {  
        int PosIndex = Indices[i];  
        if(PosIndex >= 0 && PosIndex < (int)m_vMoneyBagPositions.size()) 
        {  
            vec2 Pos = m_vMoneyBagPositions[PosIndex];  
            int RandomAmount = 10 + (rand() % 41); 
              
            CMoneyBag* pBag = new CMoneyBag(&GameServer()->m_World, Pos, RandomAmount, -1);  
            m_vpActiveMoneyBags.push_back(pBag);  
        }  
    }  
      

}

bool CGameControllerBausur::CanCollide(int ClientId1, int ClientId2)  
{  
    // 自己总是可以与自己碰撞  
    if(ClientId1 == ClientId2)  
        return true;  
      
    // 检查玩家状态  
    bool IsInfected1 = IsInfected(ClientId1);  
    bool IsInfected2 = IsInfected(ClientId2);  
      
    // 如果两个都是感染者，禁用碰撞  
    if(IsInfected1 && IsInfected2)  
        return false;  
      
    // 其他情况（人类与人类，人类与感染者）允许碰撞  
    return true;  
}

void CGameControllerBausur::ScanCarTiles()  
{  
 
    CLayers *pLayers = GameServer()->Layers();  
    const CMapItemLayerTilemap *pTileMap = pLayers->GameLayer();  
    const CTile *pTiles = static_cast<CTile *>(pLayers->Map()->GetData(pTileMap->m_Data));  
      
    if(!pTileMap || !pTiles)  
    {  

        return;  
    }  
      
    m_vCarPositions.clear();   
      
 
    for(int y = 0; y < pTileMap->m_Height; y++)  
    {  
        for(int x = 0; x < pTileMap->m_Width; x++)  
        {  
            int Index = y * pTileMap->m_Width + x;  
            int TileIndex = pTiles[Index].m_Index;  
              
 
            if(TileIndex == TILE_CAR)  
            {  
                vec2 Position = vec2(x * 32.0f + 16.0f, y * 32.0f + 16.0f);  
                m_vCarPositions.push_back(Position); // 记录汽车生成位置  

            }  
        }  
    }  
      
}

void CGameControllerBausur::CreateCarsAtPositions()  
{  
    DestroyAllCars(); // 先清理旧的汽车  
      
    for(const vec2& Pos : m_vCarPositions)  
    {  
        CCar *pCar = new CCar(&GameServer()->m_World, Pos, -1);  
        m_vpCars.push_back(pCar);  
    }  
      
    dbg_msg("bausur", "创建了 %d 辆汽车", (int)m_vpCars.size());  
}  
  
void CGameControllerBausur::DestroyAllCars()  
{  
  
    m_vpCars.clear();  
}


  
bool CGameControllerBausur::CanSpawn(int Team, vec2 *pOutPos, int DDTeam)  
{  
    if(Team == TEAM_SPECTATORS)  
        return false;  
  

    bool UseZombieSpawn = false;  
    for(int i = 0; i < MAX_CLIENTS; i++)  
    {  
        CPlayer *pPlayer = GameServer()->m_apPlayers[i];  
        if(pPlayer && pPlayer->GetTeam() == Team && !pPlayer->GetCharacter())  
        {  
            if(IsInfected(i) || IsZombieBot(i))  
            {  
                UseZombieSpawn = true;  
                break;  
            }  
        }  
    }  
      
    if(UseZombieSpawn && !m_avZombieSpawnPoints.empty())  
    {  
  
        *pOutPos = m_avZombieSpawnPoints[rand() % m_avZombieSpawnPoints.size()];  
        return true;  
    }  
      

    return CGameControllerVanilla::CanSpawn(Team, pOutPos, DDTeam);  
}

void CGameControllerBausur::ScanZombieSpawnTiles()  
{  

    CLayers *pLayers = GameServer()->Layers();  
    const CMapItemLayerTilemap *pTileMap = pLayers->GameLayer();  
    const CTile *pTiles = static_cast<CTile *>(pLayers->Map()->GetData(pTileMap->m_Data));  
      
    if(!pTileMap || !pTiles)  
    {  

        return;  
    }  
      
    m_avZombieSpawnPoints.clear(); // 清空旧的出生点  
      

    for(int y = 0; y < pTileMap->m_Height; y++)  
    {  
        for(int x = 0; x < pTileMap->m_Width; x++)  
        {  
            int Index = y * pTileMap->m_Width + x;  
            int TileIndex = pTiles[Index].m_Index;  
              
            // 如果图块索引是TILE_ZOMBIE_SPAWN  
            if(TileIndex == TILE_ZOMBIE_SPAWN)  
            {  
                vec2 Position = vec2(x * 32.0f + 16.0f, y * 32.0f + 16.0f);  
                m_avZombieSpawnPoints.push_back(Position);  
            }  
        }  
    }  
      

}

void CGameControllerBausur::TeleportHumansFromDestroyedBase(int DestroyedBaseIndex)  
{  
    if(DestroyedBaseIndex < 0 || DestroyedBaseIndex >= (int)m_vBasePositions.size())  
        return;  
          
    vec2 DestroyedBasePos = m_vBasePositions[DestroyedBaseIndex];  
    const float BaseRadius = 20 * 32.0f; // 基地半径，与IsPlayerInBaseRange保持一致  
      
    // 寻找其他未被摧毁的基地  
    std::vector<int> ValidBases;  
    for(int i = 0; i < (int)m_vBasePositions.size(); i++)  
    {  
        if(i != DestroyedBaseIndex && !IsGeneratorDestroyed(i))  
        {  
            ValidBases.push_back(i);  
        }  
    }  
      
    // 如果没有其他基地，则不传送  
    if(ValidBases.empty())  
        return;  
          
    // 遍历所有玩家，传送在摧毁基地范围内的人类  
    for(int i = 0; i < MAX_CLIENTS; i++)  
    {  
        if(!GameServer()->m_apPlayers[i])  
            continue;  
              
        CCharacter *pChr = GameServer()->m_apPlayers[i]->GetCharacter();  
        if(!pChr || !pChr->IsAlive() || !IsHuman(i))  
            continue;  
              
        // 检查玩家是否在被摧毁的基地范围内  
        float Distance = distance(pChr->GetPos(), DestroyedBasePos);  
        if(Distance <= BaseRadius)  
        {  
            // 随机选择一个有效基地进行传送  
            int RandomBaseIndex = ValidBases[rand() % ValidBases.size()];  
            vec2 TargetPos = m_vBasePositions[RandomBaseIndex];  

            GameServer()->Teleport(pChr, TargetPos);  
            pChr->ResetJumps();  
            pChr->UnFreeze();  
            pChr->SetVelocity(vec2(0, 0));  
              
            // 发送提示消息  
            GameServer()->SendChatTarget(i, "当前基地被摧毁，已将你传送到安全位置。");  
        }  
    }  
}



void CGameControllerBausur::ShowVoteShopToPlayer(int ClientId)  
{  
    if(!GameServer()->m_apPlayers[ClientId])  
        return;  
          
    // 清空现有投票选项  
    GameServer()->ClearPersonalVotes(ClientId);  
      
    // 获取玩家信息  
    const char* pPlayerName = GameServer()->Server()->ClientName(ClientId);  
    int PlayerCoins = GetCoins(ClientId);  
      
    // 获取玩家身份状态  
    const char* pPlayerStatus = "";  
    if(IsHuman(ClientId))  
        pPlayerStatus = "人类";  
    else if(IsInfected(ClientId))  
        pPlayerStatus = "感染";  
    else if(IsDowned(ClientId))  
        pPlayerStatus = "倒地";  
    else if(IsGhost(ClientId))  
        pPlayerStatus = "幽灵";
      
    // 第一行：玩家名称、金币和身份  
    char aBuf[256];  
    str_format(aBuf, sizeof(aBuf), "玩家: %s | 金币: %d | 身份: %s", pPlayerName, PlayerCoins, pPlayerStatus);  
    GameServer()->AddPersonalVote(ClientId, aBuf, "null");  
      
    // 如果是感染者或倒地玩家，只显示第一行  
    if(IsInfected(ClientId) || IsDowned(ClientId))  
    {  
        return;  
    }  
    if(IsGhost(ClientId))  
    {  
        GameServer()->AddPersonalVote(ClientId, "=== 幽灵商店 ===", "null");  
        
        // 检查是否已使用显影剂  
        if(!m_aPlayerUsedRevivePotion[ClientId])  
        {  
            GameServer()->AddPersonalVote(ClientId, "显影剂          | 立即复活无惩罚  | 1000coins", "buy_revive_potion");  
        }  
        else  
        {  
            GameServer()->AddPersonalVote(ClientId, "显影剂          | 立即复活无惩罚  | 已使用", "null");  
        }  
        
        GameServer()->AddPersonalVote(ClientId, "等待昼夜切换自动复活（金币减半+武器重置）", "null");  
        return;  
    }
      
    // 人类 

    CCharacter *pChr = GameServer()->m_apPlayers[ClientId]->GetCharacter();  
    int Health = 0, Armor = 0;  
    if(pChr)  
    {  
        Health = pChr->GetHealth();  
        Armor = pChr->GetArmor();  
    }  
      
    // 第二行：生命值显示（可点击恢复）  
    char aHealthDisplay[128] = "";  
    for(int i = 0; i < 10; i++)  
    {  
        if(i < Health)  
            str_append(aHealthDisplay, "♥", sizeof(aHealthDisplay));  
        else  
            str_append(aHealthDisplay, "♡", sizeof(aHealthDisplay));  
    }  
    str_format(aBuf, sizeof(aBuf), "生命值: %s (%d/10) [15金币/格]", aHealthDisplay, Health);  
    GameServer()->AddPersonalVote(ClientId, aBuf, "heal_health");  
      
    // 第三行：护甲值显示（可点击恢复）  
    char aArmorDisplay[128] = "";  
    for(int i = 0; i < 10; i++)  
    {  
        if(i < Armor)  
            str_append(aArmorDisplay, "■", sizeof(aArmorDisplay));  
        else  
            str_append(aArmorDisplay, "□", sizeof(aArmorDisplay));  
    }  
    str_format(aBuf, sizeof(aBuf), "护甲值: %s (%d/10) [10金币/格]", aArmorDisplay, Armor);  
    GameServer()->AddPersonalVote(ClientId, aBuf, "heal_armor");  
      


    GameServer()->AddPersonalVote(ClientId, "=== 武器商店 ===", "null");  
  
    //榴弹炮    
    int GrenadeLv = m_aPlayerWeaponLevels[ClientId][WEAPON_GRENADE];      
    int CurrentMode = m_aPlayerWeaponModes[ClientId][WEAPON_GRENADE];    
    int BlackholeLv = m_aPlayerBranchLevels[ClientId][WEAPON_GRENADE][WEAPON_MODE_BLACKHOLE];    
    int LandmineLv = m_aPlayerBranchLevels[ClientId][WEAPON_GRENADE][WEAPON_MODE_LANDMINE];  // 新增地雷枪等级  
    
    char aGrenadeDisplay[256];      
    const char* pNextEffect = GetNextLevelEffect(WEAPON_GRENADE, GrenadeLv);      
    int NextPrice = GetUpgradePrice(WEAPON_GRENADE, GrenadeLv);      
        
    if(GrenadeLv >= 3)      
    {      
        // 主线显示    
        if(CurrentMode == WEAPON_MODE_NORMAL)    
        {    
            str_format(aGrenadeDisplay, sizeof(aGrenadeDisplay),       
                "[榴弹炮]: Lv0 ➤ Lv1 ➤ Lv2 ➤ 𝕃𝕧𝟛 (已满级)");    
            GameServer()->AddPersonalVote(ClientId, aGrenadeDisplay, "null");    
                
            // 黑洞枪分支选项    
            char aBlackholeDisplay[256];    
            if(BlackholeLv == 0)    
            {    
                str_format(aBlackholeDisplay, sizeof(aBlackholeDisplay),     
                    "➤黑洞枪: 点击解锁 (100金币)");    
                GameServer()->AddPersonalVote(ClientId, aBlackholeDisplay, "switch_blackhole");    
            }    
            else    
            {    
                // 构建黑洞枪等级显示    
                char aBlackholeLevelPath[128];    
                str_format(aBlackholeLevelPath, sizeof(aBlackholeLevelPath), "➤黑洞枪: ");    
                    
                for(int i = 1; i <= 3; i++)  // 黑洞枪从Lv1开始    
                {    
                    if(i > 1) str_append(aBlackholeLevelPath, " ➤ ", sizeof(aBlackholeLevelPath));    
                        
                    if(i == BlackholeLv)    
                    {    
                        char aCurrentLevel[16];    
                        str_format(aCurrentLevel, sizeof(aCurrentLevel), "𝕃𝕧%s", GetLevelSymbol(i));    
                        str_append(aBlackholeLevelPath, aCurrentLevel, sizeof(aBlackholeLevelPath));    
                    }    
                    else if(i <= BlackholeLv)    
                    {    
                        char aLevel[16];    
                        str_format(aLevel, sizeof(aLevel), "Lv%d", i);    
                        str_append(aBlackholeLevelPath, aLevel, sizeof(aBlackholeLevelPath));    
                    }    
                    else    
                    {    
                        str_append(aBlackholeLevelPath, "Lv?", sizeof(aBlackholeLevelPath));    
                    }    
                }    
                    
                str_format(aBlackholeDisplay, sizeof(aBlackholeDisplay), "%s", aBlackholeLevelPath);    
                GameServer()->AddPersonalVote(ClientId, aBlackholeDisplay, "switch_blackhole");    
            }    
            
            // 地雷枪分支选项  
            char aLandmineDisplay[256];  
            if(LandmineLv == 0)  
            {  
                str_format(aLandmineDisplay, sizeof(aLandmineDisplay),  
                    "➤地雷枪: 点击解锁 (100金币)");  
                GameServer()->AddPersonalVote(ClientId, aLandmineDisplay, "switch_landmine");  
            }  
            else  
            {  
                // 构建地雷枪等级显示  
                char aLandmineLevelPath[128];  
                str_format(aLandmineLevelPath, sizeof(aLandmineLevelPath), "➤地雷枪: ");  
                
                for(int i = 1; i <= 3; i++)  
                {  
                    if(i > 1) str_append(aLandmineLevelPath, " ➤ ", sizeof(aLandmineLevelPath));  
                    
                    if(i == LandmineLv)  
                    {  
                        char aCurrentLevel[16];  
                        str_format(aCurrentLevel, sizeof(aCurrentLevel), "𝕃𝕧%s", GetLevelSymbol(i));  
                        str_append(aLandmineLevelPath, aCurrentLevel, sizeof(aLandmineLevelPath));  
                    }  
                    else if(i <= LandmineLv)  
                    {  
                        char aLevel[16];  
                        str_format(aLevel, sizeof(aLevel), "Lv%d", i);  
                        str_append(aLandmineLevelPath, aLevel, sizeof(aLandmineLevelPath));  
                    }  
                    else  
                    {  
                        str_append(aLandmineLevelPath, "Lv?", sizeof(aLandmineLevelPath));  
                    }  
                }  
                
                str_format(aLandmineDisplay, sizeof(aLandmineDisplay), "%s", aLandmineLevelPath);  
                GameServer()->AddPersonalVote(ClientId, aLandmineDisplay, "switch_landmine");  
            }  
        }    
        else if(CurrentMode == WEAPON_MODE_BLACKHOLE) // 黑洞枪模式    
        {    
            str_format(aGrenadeDisplay, sizeof(aGrenadeDisplay),       
                "榴弹炮: Lv0 ➤ Lv1 ➤ Lv2 ➤ 𝕃𝕧𝟛 (已满级)");    
            GameServer()->AddPersonalVote(ClientId, aGrenadeDisplay, "switch_normal");    
                
            // 当前黑洞枪状态    
            char aBlackholeDisplay[256];    
            if(BlackholeLv < 3)    
            {    
                int NextPrice = GetBlackholeUpgradePrice(BlackholeLv);    
                const char* pNextEffect = GetBlackholeNextLevelEffect(BlackholeLv);    
                    
                // 构建黑洞枪等级显示    
                char aBlackholeLevelPath[128];    
                str_format(aBlackholeLevelPath, sizeof(aBlackholeLevelPath), "➤[黑洞枪]: ");    
                    
                for(int i = 1; i <= 3; i++)    
                {    
                    if(i > 1) str_append(aBlackholeLevelPath, " ➤ ", sizeof(aBlackholeLevelPath));    
                        
                    if(i == BlackholeLv)    
                    {    
                        char aCurrentLevel[16];    
                        str_format(aCurrentLevel, sizeof(aCurrentLevel), "𝕃𝕧%s", GetLevelSymbol(i));    
                        str_append(aBlackholeLevelPath, aCurrentLevel, sizeof(aBlackholeLevelPath));    
                    }    
                    else if(i <= BlackholeLv)    
                    {    
                        char aLevel[16];    
                        str_format(aLevel, sizeof(aLevel), "Lv%d", i);    
                        str_append(aBlackholeLevelPath, aLevel, sizeof(aBlackholeLevelPath));    
                    }    
                    else    
                    {    
                        char aLevel[16];    
                        str_format(aLevel, sizeof(aLevel), "Lv%d", i);    
                        str_append(aBlackholeLevelPath, aLevel, sizeof(aBlackholeLevelPath));    
                    }    
                }    
                    
                str_format(aBlackholeDisplay, sizeof(aBlackholeDisplay),     
                    "%s (下一等级: %s, %d金币)", aBlackholeLevelPath, pNextEffect, NextPrice);    
                GameServer()->AddPersonalVote(ClientId, aBlackholeDisplay, "upgrade_blackhole");    
            }    
            else    
            {    
                str_format(aBlackholeDisplay, sizeof(aBlackholeDisplay),     
                    "➤[黑洞枪]: Lv1 ➤ Lv2 ➤ 𝕃𝕧𝟛 (已满级)");    
                GameServer()->AddPersonalVote(ClientId, aBlackholeDisplay, "null");    
            }    
        }  
        else if(CurrentMode == WEAPON_MODE_LANDMINE) // 地雷枪模式  
        {  
            str_format(aGrenadeDisplay, sizeof(aGrenadeDisplay),  
                "榴弹炮: Lv0 ➤ Lv1 ➤ Lv2 ➤ 𝕃𝕧𝟛 (已满级)");  
            GameServer()->AddPersonalVote(ClientId, aGrenadeDisplay, "switch_normal");  
            
            // 当前地雷枪状态  
            char aLandmineDisplay[256];  
            if(LandmineLv < 3)  
            {  
                int NextPrice = GetLandmineUpgradePrice(LandmineLv);  
                const char* pNextEffect = GetLandmineNextLevelEffect(LandmineLv);  
                
                // 构建地雷枪等级显示  
                char aLandmineLevelPath[128];  
                str_format(aLandmineLevelPath, sizeof(aLandmineLevelPath), "➤[地雷枪]: ");  
                
                for(int i = 1; i <= 3; i++)  
                {  
                    if(i > 1) str_append(aLandmineLevelPath, " ➤ ", sizeof(aLandmineLevelPath));  
                    
                    if(i == LandmineLv)  
                    {  
                        char aCurrentLevel[16];  
                        str_format(aCurrentLevel, sizeof(aCurrentLevel), "𝕃𝕧%s", GetLevelSymbol(i));  
                        str_append(aLandmineLevelPath, aCurrentLevel, sizeof(aLandmineLevelPath));  
                    }  
                    else if(i <= LandmineLv)  
                    {  
                        char aLevel[16];  
                        str_format(aLevel, sizeof(aLevel), "Lv%d", i);  
                        str_append(aLandmineLevelPath, aLevel, sizeof(aLandmineLevelPath));  
                    }  
                    else  
                    {  
                        char aLevel[16];  
                        str_format(aLevel, sizeof(aLevel), "Lv%d", i);  
                        str_append(aLandmineLevelPath, aLevel, sizeof(aLandmineLevelPath));  
                    }  
                }  
                
                str_format(aLandmineDisplay, sizeof(aLandmineDisplay),  
                    "%s (下一等级: %s, %d金币)", aLandmineLevelPath, pNextEffect, NextPrice);  
                GameServer()->AddPersonalVote(ClientId, aLandmineDisplay, "upgrade_landmine");  
            }  
            else  
            {  
                str_format(aLandmineDisplay, sizeof(aLandmineDisplay),  
                    "➤[地雷枪]: Lv1 ➤ Lv2 ➤ 𝕃𝕧𝟛 (已满级)");  
                GameServer()->AddPersonalVote(ClientId, aLandmineDisplay, "null");  
            }  
        }  
    }      
    else      
    {      
        // 原有的未满级显示逻辑保持不变    
        char aLevelPath[128];      
        str_format(aLevelPath, sizeof(aLevelPath), "榴弹炮: ");      
            
        for(int i = 0; i <= 3; i++)      
        {      
            if(i > 0) str_append(aLevelPath, " ➤ ", sizeof(aLevelPath));      
                
            if(i == GrenadeLv)      
            {      
                char aCurrentLevel[16];      
                str_format(aCurrentLevel, sizeof(aCurrentLevel), "𝕃𝕧%s", GetLevelSymbol(i));      
                str_append(aLevelPath, aCurrentLevel, sizeof(aLevelPath));      
            }      
            else      
            {      
                char aLevel[16];      
                str_format(aLevel, sizeof(aLevel), "Lv%d", i);      
                str_append(aLevelPath, aLevel, sizeof(aLevelPath));      
            }      
        }      
            
        str_format(aGrenadeDisplay, sizeof(aGrenadeDisplay),       
            "%s (下一等级: %s, %d金币)", aLevelPath, pNextEffect, NextPrice);      
        GameServer()->AddPersonalVote(ClientId, aGrenadeDisplay, "upgrade_grenade");      
    }
    //霰弹枪
    int ShotgunLv = m_aPlayerWeaponLevels[ClientId][WEAPON_SHOTGUN];  
    int ShotgunMode = m_aPlayerWeaponModes[ClientId][WEAPON_SHOTGUN];  
    int DragonBreathLv = m_aPlayerBranchLevels[ClientId][WEAPON_SHOTGUN][WEAPON_MODE_DRAGONBREATH];  
    char aShotgunDisplay[256];  
    const char* pShotgunNextEffect = GetNextLevelEffect(WEAPON_SHOTGUN, ShotgunLv);  
    int ShotgunNextPrice = GetUpgradePrice(WEAPON_SHOTGUN, ShotgunLv);  
    
    if(ShotgunLv >= 3)  
    {  
        if(ShotgunMode == WEAPON_MODE_NORMAL)  
        {  
            // 主线显示  
            str_format(aShotgunDisplay, sizeof(aShotgunDisplay),  
                "[霰弹枪]: Lv0 ➤ Lv1 ➤ Lv2 ➤ 𝕃𝕧𝟛 (已满级)");  
            GameServer()->AddPersonalVote(ClientId, aShotgunDisplay, "null");  
            
            // 龙息弹分支选项  
            char aDragonBreathDisplay[256];  
            if(DragonBreathLv == 0)  
            {  
                str_format(aDragonBreathDisplay, sizeof(aDragonBreathDisplay),  
                    "➤龙息弹: 点击解锁 (100金币)");  
                GameServer()->AddPersonalVote(ClientId, aDragonBreathDisplay, "switch_dragonbreath");  
            }  
            else  
            {  
                // 构建龙息弹等级显示  
                char aDragonBreathLevelPath[128];  
                str_format(aDragonBreathLevelPath, sizeof(aDragonBreathLevelPath), "➤龙息弹: ");  
                
                for(int i = 1; i <= 3; i++)  
                {  
                    if(i > 1) str_append(aDragonBreathLevelPath, " ➤ ", sizeof(aDragonBreathLevelPath));  
                    
                    if(i == DragonBreathLv)  
                    {  
                        char aCurrentLevel[16];  
                        str_format(aCurrentLevel, sizeof(aCurrentLevel), "𝕃𝕧%s", GetLevelSymbol(i));  
                        str_append(aDragonBreathLevelPath, aCurrentLevel, sizeof(aDragonBreathLevelPath));  
                    }  
                    else if(i <= DragonBreathLv)  
                    {  
                        char aLevel[16];  
                        str_format(aLevel, sizeof(aLevel), "Lv%d", i);  
                        str_append(aDragonBreathLevelPath, aLevel, sizeof(aDragonBreathLevelPath));  
                    }  
                    else  
                    {  
                        str_append(aDragonBreathLevelPath, "Lv?", sizeof(aDragonBreathLevelPath));  
                    }  
                }  
                
                str_format(aDragonBreathDisplay, sizeof(aDragonBreathDisplay), "%s", aDragonBreathLevelPath);  
                GameServer()->AddPersonalVote(ClientId, aDragonBreathDisplay, "switch_dragonbreath");  
            }  
        }  
        else if(ShotgunMode == WEAPON_MODE_DRAGONBREATH) // 龙息弹模式  
        {  
            str_format(aShotgunDisplay, sizeof(aShotgunDisplay),  
                "霰弹枪: Lv0 ➤ Lv1 ➤ Lv2 ➤ 𝕃𝕧𝟛 (已满级)");  
            GameServer()->AddPersonalVote(ClientId, aShotgunDisplay, "switch_shotgun_normal");  
            
            // 当前龙息弹状态  
            char aDragonBreathDisplay[256];  
            if(DragonBreathLv < 3)  
            {  
                int NextPrice = GetDragonBreathUpgradePrice(DragonBreathLv);  
                const char* pNextEffect = GetDragonBreathNextLevelEffect(DragonBreathLv);  
                
                // 构建龙息弹等级显示  
                char aDragonBreathLevelPath[128];  
                str_format(aDragonBreathLevelPath, sizeof(aDragonBreathLevelPath), "➤[龙息弹]: ");  
                
                for(int i = 1; i <= 3; i++)  
                {  
                    if(i > 1) str_append(aDragonBreathLevelPath, " ➤ ", sizeof(aDragonBreathLevelPath));  
                    
                    if(i == DragonBreathLv)  
                    {  
                        char aCurrentLevel[16];  
                        str_format(aCurrentLevel, sizeof(aCurrentLevel), "𝕃𝕧%s", GetLevelSymbol(i));  
                        str_append(aDragonBreathLevelPath, aCurrentLevel, sizeof(aDragonBreathLevelPath));  
                    }  
                    else if(i <= DragonBreathLv)  
                    {  
                        char aLevel[16];  
                        str_format(aLevel, sizeof(aLevel), "Lv%d", i);  
                        str_append(aDragonBreathLevelPath, aLevel, sizeof(aDragonBreathLevelPath));  
                    }  
                    else  
                    {  
                        char aLevel[16];  
                        str_format(aLevel, sizeof(aLevel), "Lv%d", i);  
                        str_append(aDragonBreathLevelPath, aLevel, sizeof(aDragonBreathLevelPath));  
                    }  
                }  
                
                str_format(aDragonBreathDisplay, sizeof(aDragonBreathDisplay),  
                    "%s (下一等级: %s, %d金币)", aDragonBreathLevelPath, pNextEffect, NextPrice);  
                GameServer()->AddPersonalVote(ClientId, aDragonBreathDisplay, "upgrade_dragonbreath");  
            }  
            else  
            {  
                str_format(aDragonBreathDisplay, sizeof(aDragonBreathDisplay),  
                    "➤[龙息弹]: Lv1 ➤ Lv2 ➤ 𝕃𝕧𝟛 (已满级)");  
                GameServer()->AddPersonalVote(ClientId, aDragonBreathDisplay, "null");  
            }  
        }  
    }  
    else  
    {  
        // 霰弹枪未满级的显示逻辑  
        char aShotgunLevelPath[128];  
        str_format(aShotgunLevelPath, sizeof(aShotgunLevelPath), "霰弹枪: ");  
        
        for(int i = 0; i <= 3; i++)  
        {  
            if(i > 0) str_append(aShotgunLevelPath, " ➤ ", sizeof(aShotgunLevelPath));  
            
            if(i == ShotgunLv)  
            {  
                char aCurrentLevel[16];  
                str_format(aCurrentLevel, sizeof(aCurrentLevel), "𝕃𝕧%s", GetLevelSymbol(i));  
                str_append(aShotgunLevelPath, aCurrentLevel, sizeof(aShotgunLevelPath));  
            }  
            else  
            {  
                char aLevel[16];  
                str_format(aLevel, sizeof(aLevel), "Lv%d", i);  
                str_append(aShotgunLevelPath, aLevel, sizeof(aShotgunLevelPath));  
            }  
        }  
        
        str_format(aShotgunDisplay, sizeof(aShotgunDisplay),  
            "%s (下一等级: %s, %d金币)", aShotgunLevelPath, pShotgunNextEffect, ShotgunNextPrice);  
        GameServer()->AddPersonalVote(ClientId, aShotgunDisplay, "upgrade_shotgun");  
    }

        
    // 第五行开始：商店内容  
    if(IsPlayerInBaseRange(ClientId) || m_aPlayerHasPortableShop[ClientId])    
    {    
        GameServer()->AddPersonalVote(ClientId, "=== 基地商店 ===", "null");    
          
        // 表头 - 直接显示，不加分隔符    
        GameServer()->AddPersonalVote(ClientId, "商品名称        | 商品描述      | 价格", "null");    
          
        // 现有商品...  
        if(!m_aPlayerHasPortableShop[ClientId])    
        {    
            GameServer()->AddPersonalVote(ClientId, "便携式购买站    | 随时随地购物  | 200coins", "buy_item_1");    
        }    
        else    
        {    
            GameServer()->AddPersonalVote(ClientId, "便携式购买站    | 随时随地购物  | 已拥有", "null");    
        }    
        GameServer()->AddPersonalVote(ClientId, "集束炸弹        | 范围攻击武器  | 150coins", "buy_item_2");  
          
        // 新增：弹药箱空投选项  
        GameServer()->AddPersonalVote(ClientId, "弹药箱空投      | 3次弹药补充   | 100coins", "buy_item_4");  
        if(!m_aPlayerHasTotem[ClientId])  
        {  
            GameServer()->AddPersonalVote(ClientId, "不死图腾        | 抵挡致命伤害  | 500coins", "buy_item_5");  
        }  
        else if(!m_aPlayerUsedTotem[ClientId])  
        {  
            GameServer()->AddPersonalVote(ClientId, "不死图腾        | 抵挡致命伤害  | 已拥有", "null");  
        }  
        else  
        {  
            GameServer()->AddPersonalVote(ClientId, "不死图腾        | 抵挡致命伤害  | 已使用", "null");  
        }
        GameServer()->AddPersonalVote(ClientId, "冰冻陷阱        | 冰冻僵尸5秒   | 200coins", "buy_item_6");
        GameServer()->AddPersonalVote(ClientId, "自动炮台        | 攻击附近僵尸  | 300coins", "buy_item_7");
    }   
    else    
    {    
        GameServer()->AddPersonalVote(ClientId, "请前往基地范围内购买", "null");    
    } 
}

  
void CGameControllerBausur::AddShopItem(int ClientId, int ItemId, const char* pItemName, int Price)  
{  
    char aBuf[256];  
    char aCommand[32];  
      
    str_format(aBuf, sizeof(aBuf), "%d. %s - %d金币", ItemId, pItemName, Price);  
    str_format(aCommand, sizeof(aCommand), "buy_item_%d", ItemId);  
      
    GameServer()->AddPersonalVote(ClientId, aBuf, aCommand);  
}  
  
void CGameControllerBausur::UpdateVoteShop()  
{  
    for(int i = 0; i < MAX_CLIENTS; i++)  
    {  
        if(GameServer()->m_apPlayers[i] && GameServer()->m_apPlayers[i]->GetCharacter())  
        {  
            ShowVoteShopToPlayer(i);  
        }  
    }  
}

void CGameControllerBausur::HealPlayerHealth(int ClientId)  
{  
    CPlayer *pPlayer = GameServer()->m_apPlayers[ClientId];  
    if(!pPlayer) return;  
    CCharacter *pChr = pPlayer->GetCharacter();  
    if(!pChr) return;  
      
    const int HEALTH_HEAL_COST = 15;  
      
    // 检查金币是否足够  
    if(GetCoins(ClientId) < HEALTH_HEAL_COST)  
    {  
        GameServer()->SendChatTarget(ClientId, "金币不足！恢复生命值需要15金币");  
        return;  
    }  
      
    // 检查生命值是否已满  
    if(pChr->GetHealth() >= 10)   
    {  
        GameServer()->SendChatTarget(ClientId, "生命值已满！");  
        return;  
    }  
      
    // 扣除金币并恢复生命值  
    AddCoins(ClientId, -HEALTH_HEAL_COST);  
    pChr->IncreaseHealth(1);  
      
    GameServer()->SendChatTarget(ClientId, "恢复1点生命值！花费15金币");  
}  
  
void CGameControllerBausur::HealPlayerArmor(int ClientId)  
{  
    CPlayer *pPlayer = GameServer()->m_apPlayers[ClientId];  
    if(!pPlayer) return;  
    CCharacter *pChr = pPlayer->GetCharacter();  
    if(!pChr) return;  
      
    const int ARMOR_HEAL_COST = 10;  
      
    // 检查金币是否足够  
    if(GetCoins(ClientId) < ARMOR_HEAL_COST)  
    {  
        GameServer()->SendChatTarget(ClientId, "金币不足！恢复护甲值需要10金币");  
        return;  
    }  
      
    // 检查护甲值是否已满  
    if(pChr->GetArmor() >= 10)  
    {  
        GameServer()->SendChatTarget(ClientId, "护甲值已满！");  
        return;  
    }  
      
    // 扣除金币并恢复护甲值  
    AddCoins(ClientId, -ARMOR_HEAL_COST);  
    pChr->IncreaseArmor(1);  
      
    GameServer()->SendChatTarget(ClientId, "恢复1点护甲值！花费10金币");  
}

void CGameControllerBausur::LaunchClusterBomb(int ClientId)  
{  
    CPlayer *pPlayer = GameServer()->m_apPlayers[ClientId];  
    if(!pPlayer) return;  
    CCharacter *pChr = pPlayer->GetCharacter();  
    if(!pChr) return;  
      
    // 获取玩家当前位置，向上30格  
    vec2 PlayerPos = pChr->GetPos();  
    vec2 BombPos = PlayerPos + vec2(0, -30 * 32.0f); // 30格 * 32像素/格  
      
    // 创建延迟爆炸任务  
    ClusterBombData BombData;  
    BombData.m_Pos = BombPos;  
    BombData.m_Owner = ClientId;  
    BombData.m_StartTick = Server()->Tick() + Server()->TickSpeed(); // 1秒延迟  
    BombData.m_ShotsRemaining = 3;  
    BombData.m_NextShotTick = BombData.m_StartTick;  
      
    m_vClusterBombs.push_back(BombData);  
}  
  
void CGameControllerBausur::UpdateClusterBombs()  
{  
    for(auto it = m_vClusterBombs.begin(); it != m_vClusterBombs.end();)  
    {  
        ClusterBombData &Bomb = *it;  
          
        if(Server()->Tick() >= Bomb.m_NextShotTick && Bomb.m_ShotsRemaining > 0)  
        {  
            // 发射一轮集束炸弹  
            FireClusterBombRound(Bomb.m_Pos, Bomb.m_Owner);  
              
            Bomb.m_ShotsRemaining--;  
            Bomb.m_NextShotTick = Server()->Tick() + Server()->TickSpeed() / 2; // 0.5秒间隔  
              
            if(Bomb.m_ShotsRemaining <= 0)  
            {  
                it = m_vClusterBombs.erase(it);  
                continue;  
            }  
        }  
        ++it;  
    }  
}  
  
void CGameControllerBausur::FireClusterBombRound(vec2 CenterPos, int Owner)
{
	// 向左右各扩展5格，总共11个榴弹
	for(int i = -10; i <= 10; i++)
	{
		vec2 GrenadePos = CenterPos + vec2(i * 32.0f, 0);

		
		int GrenadeLifetime = (int)(Server()->TickSpeed() * 5.0f); 

		
		new CProjectile(
			&GameServer()->m_World, 
			WEAPON_GRENADE, 
			Owner, 
			GrenadePos, 
			vec2(0, 0.8f), 
			GrenadeLifetime, 
			false, 
			true, 
			SOUND_GRENADE_EXPLODE, 
			vec2(0, 0.8f) 
		);
	}
}

void CGameControllerBausur::ScanInteractiveShieldTiles()  
{  
    dbg_msg("bausur", "正在扫描交互式盾牌位置...");  
    CLayers *pLayers = GameServer()->Layers();  
    const CMapItemLayerTilemap *pTileMap = pLayers->GameLayer();  
    const CTile *pTiles = static_cast<CTile *>(pLayers->Map()->GetData(pTileMap->m_Data));  
  
    if(!pTileMap || !pTiles)  
    {  
        dbg_msg("bausur", "无法打开地图文件");  
        return;  
    }  
  
    m_vInteractiveShieldPositions.clear();  
  
    for(int y = 0; y < pTileMap->m_Height; y++)  
    {  
        for(int x = 0; x < pTileMap->m_Width; x++)  
        {  
            int Index = y * pTileMap->m_Width + x;  
            int TileIndex = pTiles[Index].m_Index;  
  
            if(TileIndex == TILE_INTERACTIVE_SHIELD)  
            {  
                vec2 Position = vec2(x * 32.0f + 16.0f, y * 32.0f + 16.0f);  
                m_vInteractiveShieldPositions.push_back(Position);  
                dbg_msg("bausur", "在 (%d, %d)处发现交互式盾牌位置 (%.1f, %.1f)", x, y, Position.x, Position.y);  
            }  
        }  
    }  
  
    dbg_msg("bausur", "总共发现 %d 个交互式盾牌位置", (int)m_vInteractiveShieldPositions.size());  
}  
  
void CGameControllerBausur::CreateInteractiveShieldsAtPositions()  
{  
    DestroyAllInteractiveShields();  
      
    for(const vec2& Pos : m_vInteractiveShieldPositions)  
    {  
        CInteractiveShield *pShield = new CInteractiveShield(&GameServer()->m_World, Pos);  
        m_vpInteractiveShields.push_back(pShield);  
    }  
      
    dbg_msg("bausur", "创建了 %d 个交互式盾牌", (int)m_vpInteractiveShields.size());  
}  
  
void CGameControllerBausur::DestroyAllInteractiveShields()  
{  
 
    for(int i = (int)m_vpInteractiveShields.size() - 1; i >= 0; i--)  
    {  
        CInteractiveShield* pShield = m_vpInteractiveShields[i];  
        if(pShield && !pShield->IsDestroyed())  
        {  
            pShield->Reset();  
        }  
        m_vpInteractiveShields.erase(m_vpInteractiveShields.begin() + i);  
    }  
}

void CGameControllerBausur::CheckHammerHitShields(int ClientId, vec2 HammerPos)    
{    
    if(ClientId < 0 || ClientId >= MAX_CLIENTS)    
        return;    
            
    CPlayer *pPlayer = GameServer()->m_apPlayers[ClientId];    
    if(!pPlayer || !IsHuman(ClientId))    
        return;    
            
    // 安全地遍历盾牌列表，从后往前删除避免迭代器失效    
    for(int i = (int)m_vpInteractiveShields.size() - 1; i >= 0; i--)    
    {    
        CInteractiveShield *pShield = m_vpInteractiveShields[i];    
        if(pShield && !pShield->IsDestroyed() &&     
           distance(HammerPos, pShield->GetPos()) < 64.0f)    
        {    
            // 检查是否已经召唤过boss  
            if(m_RelicBossAlreadySummoned)  
            {  
                GameServer()->SendChatTarget(ClientId, "遗迹Boss已经被召唤过了！");  
                GameServer()->CreateHammerHit(pShield->GetPos());  
                GameServer()->CreateSound(pShield->GetPos(), SOUND_HAMMER_HIT);  
                return;  
            }  
              
            // 检查玩家金币是否足够  
            if(GetCoins(ClientId) < 100)  
            {  
                GameServer()->SendChatTarget(ClientId, "金币不足！需要100金币召唤遗迹Boss！");  
                GameServer()->CreateHammerHit(pShield->GetPos());  
                GameServer()->CreateSound(pShield->GetPos(), SOUND_HAMMER_HIT);  
                return;  
            }  
              
            // 扣除金币并召唤boss  
            AddCoins(ClientId, -100);  
            SpawnRelicBoss(pShield->GetPos());  
            m_RelicBossAlreadySummoned = true;  
              
            // 特效和消息  
            GameServer()->CreateHammerHit(pShield->GetPos());  
            GameServer()->CreateSound(pShield->GetPos(), SOUND_HAMMER_HIT);  
            GameServer()->SendPriorityBroadcast("遗迹Boss已被召唤！", -1, 3, 5);  
              
            char aBuf[256];  
            str_format(aBuf, sizeof(aBuf), "%s 召唤了遗迹Boss！", Server()->ClientName(ClientId));  
            GameServer()->SendPriorityBroadcast(aBuf, -1, 2, 3);  
              
            return;    
        }    
        else if(pShield && pShield->IsDestroyed())    
        {    
            // 清理已摧毁的盾牌    
            m_vpInteractiveShields.erase(m_vpInteractiveShields.begin() + i);    
        }    
    }    
}

bool CGameControllerBausur::IsRelicBossBot(int ClientId)    
{    
    if(ClientId < 0 || ClientId >= MAX_CLIENTS)    
    {  
        dbg_msg("relic_boss", "IsRelicBossBot: 无效ClientId %d", ClientId);  
        return false;    
    }  
      
    bool IsRelic = Server()->IsRelicBossBot(ClientId);  
    if(IsRelic)  
    {  
        dbg_msg("relic_boss", "确认ClientId %d 是遗迹Boss", ClientId);  
    }  
      
    return IsRelic;  
} 
  
int CGameControllerBausur::GetDesiredRelicBossBotCount()    
{    
    return m_RelicBossSpawned ? 1 : 0;    
}  
  
void CGameControllerBausur::SpawnRelicBoss(vec2 SpawnPos)    
{    
    if(m_RelicBossSpawned)    
    {  
        dbg_msg("relic_boss", "Boss已经被召唤过了");  
        return;    
    }  
          
    m_RelicBossSpawned = true;    
    m_RelicBossSpawnPos = SpawnPos;    
    m_RelicBossHealth =50;    
    m_vRelicBossDamageStats.clear();    
      
    dbg_msg("relic_boss", "召唤遗迹Boss！位置: (%.1f, %.1f)，初始血量: %d", SpawnPos.x, SpawnPos.y, m_RelicBossHealth);  
      
    // 触发服务器更新遗迹boss    
    Server()->UpdateRelicBossBots(false);    
}
  
void CGameControllerBausur::OnRelicBossDeath()    
{    
    // 按伤害排序并分发奖励    
    std::sort(m_vRelicBossDamageStats.begin(), m_vRelicBossDamageStats.end(),     
              [](const std::pair<int, int>& a, const std::pair<int, int>& b) {    
                  return a.second > b.second;    
              });    
      
    int Rewards[] = {1500, 1000, 750, 500, 250};    
    for(int i = 0; i < std::min(5, (int)m_vRelicBossDamageStats.size()); i++)    
    {    
        int ClientId = m_vRelicBossDamageStats[i].first;    
        if(ClientId >= 0 && ClientId < MAX_CLIENTS && GameServer()->m_apPlayers[ClientId])  
        {  
            AddCoins(ClientId, Rewards[i]);    
              
            char aBuf[256];    
            str_format(aBuf, sizeof(aBuf), "击败遗迹Boss奖励：%d金币！(伤害排名第%d)", Rewards[i], i+1);    
            GameServer()->SendChatTarget(ClientId, aBuf);    
        }  
    }    
      
    // 广播boss死亡消息  
    GameServer()->SendPriorityBroadcast("遗迹Boss已被击败！勇士们获得了丰厚奖励！", -1, 3, 5);    
      
    // 重置boss状态  
    m_RelicBossSpawned = false;    
    m_RelicBossClientId = -1;  
    m_RelicBossHealth =50;  
    m_vRelicBossDamageStats.clear();  
}
  
void CGameControllerBausur::AddRelicBossDamage(int ClientId, int Damage)    
{    
    for(auto& stat : m_vRelicBossDamageStats)    
    {    
        if(stat.first == ClientId)    
        {    
            stat.second += Damage;    
            return;    
        }    
    }    
    m_vRelicBossDamageStats.push_back({ClientId, Damage});    
}

void CGameControllerBausur::CheckPlayersNearShields()  
{  
    if(m_RelicBossAlreadySummoned)  
        return;  
          
    for(int i = 0; i < MAX_CLIENTS; i++)  
    {  
        CPlayer *pPlayer = GameServer()->m_apPlayers[i];  
        if(!pPlayer || !IsHuman(i))  
            continue;  
              
        CCharacter *pChr = pPlayer->GetCharacter();  
        if(!pChr || !pChr->IsAlive())  
            continue;  
              
        vec2 PlayerPos = pChr->GetPos();  
          
        // 检查是否接近任何交互式盾牌  
        for(const auto& pShield : m_vpInteractiveShields)  
        {  
            if(!pShield || pShield->IsDestroyed())  
                continue;  
                  
            float Distance = distance(PlayerPos, pShield->GetPos());  
            if(Distance < 128.0f) // 4格范围内显示提示  
            {  
                char aBuf[256];  
                str_format(aBuf, sizeof(aBuf),   
                    "锤击盾牌花费100金币召唤遗迹Boss！击败可获得丰厚奖励！");  
                GameServer()->SendChatTarget(i, aBuf);  
                break; // 只显示一次提示  
            }  
        }  
    }  
}

void CGameControllerBausur::ScanSupplyBoxTiles()  
{  
    dbg_msg("bausur", "正在扫描物资箱位置...");  
    CLayers *pLayers = GameServer()->Layers();  
    const CMapItemLayerTilemap *pTileMap = pLayers->GameLayer();  
    const CTile *pTiles = static_cast<CTile *>(pLayers->Map()->GetData(pTileMap->m_Data));  
  
    if(!pTileMap || !pTiles)  
    {  
        dbg_msg("bausur", "无法打开地图文件");  
        return;  
    }  
  
    m_vSupplyBoxPositions.clear();  
  
    // 遍历地图的每一个图块  
    for(int y = 0; y < pTileMap->m_Height; y++)  
    {  
        for(int x = 0; x < pTileMap->m_Width; x++)  
        {  
            int Index = y * pTileMap->m_Width + x;  
            int TileIndex = pTiles[Index].m_Index;  
  
            // 如果图块索引是TILE_BOX  
            if(TileIndex == TILE_BOX)  
            {  
                vec2 Position = vec2(x * 32.0f + 16.0f, y * 32.0f + 16.0f);  
                m_vSupplyBoxPositions.push_back(Position);  
                dbg_msg("bausur", "在 (%d, %d)处发现物资箱位置 (%.1f, %.1f)", x, y, Position.x, Position.y);  
            }  
        }  
    }  
  
    dbg_msg("bausur", "总共发现 %d 个物资箱位置", (int)m_vSupplyBoxPositions.size());  
}  
  
void CGameControllerBausur::CreateSupplyBoxesAtPositions()  
{  
    DestroyAllSupplyBoxes();  
      
    for(const vec2& Pos : m_vSupplyBoxPositions)  
    {  
        // 随机决定箱子大小（1格或2格）  
        int BoxSize = (rand() % 2) + 1;  
        CSupplyBox *pBox = new CSupplyBox(&GameServer()->m_World, Pos, BoxSize);  
        m_vpSupplyBoxes.push_back(pBox);  
    }  
      
    dbg_msg("bausur", "创建了 %d 个物资箱", (int)m_vpSupplyBoxes.size());  
}  
  
void CGameControllerBausur::DestroyAllSupplyBoxes()  
{  

    for(int i = (int)m_vpSupplyBoxes.size() - 1; i >= 0; i--)  
    {  
        CSupplyBox* pBox = m_vpSupplyBoxes[i];  
        if(pBox && !pBox->IsDestroyed())  
        {  
            pBox->Reset();  
        }  
        m_vpSupplyBoxes.erase(m_vpSupplyBoxes.begin() + i);  
    }  
}  
  
void CGameControllerBausur::UpdateSupplyBoxes()  
{  
    // 清理已销毁的物资箱  
    for(int i = (int)m_vpSupplyBoxes.size() - 1; i >= 0; i--)  
    {  
        CSupplyBox* pBox = m_vpSupplyBoxes[i];  
        if(pBox && (pBox->IsDestroyed() || pBox->IsOpened()))  
        {  
            m_vpSupplyBoxes.erase(m_vpSupplyBoxes.begin() + i);  
        }  
    }  
}

const char* CGameControllerBausur::GetLevelSymbol(int Level)  
{  
    switch(Level)  
    {  
        case 0: return "𝟘";  
        case 1: return "𝟙";   
        case 2: return "𝟚";  
        case 3: return "𝟛";  
        default: return "𝟘";  
    }  
}  
  
const char* CGameControllerBausur::GetNextLevelEffect(int WeaponType, int CurrentLevel)    
{    
    if(CurrentLevel >= 3) return "已满级";    
        
    if(WeaponType == WEAPON_GRENADE)    
    {    
        switch(CurrentLevel)    
        {    
            case 0: return "普通榴弹";    
            case 1: return "散射3榴弹";    
            case 2: return "快速射击(冷却-50%)";    
            default: return "";    
        }    
    }  
      
    // 新增霰弹枪升级描述  
    if(WeaponType == WEAPON_SHOTGUN)    
    {    
        switch(CurrentLevel)    
        {    
            case 0: return "解锁霰弹枪";    
            case 1: return "弹丸伤害翻倍";    
            case 2: return "射速+50%";    
            default: return "";    
        }    
    }  
      
    return "";    
} 
  
int CGameControllerBausur::GetUpgradePrice(int WeaponType, int CurrentLevel)    
{    
    if(CurrentLevel >= 3) return -1; // 已满级    
        
    if(WeaponType == WEAPON_GRENADE)    
    {    
        int Prices[] = {100, 200, 300}; // Lv0->Lv1, Lv1->Lv2, Lv2->Lv3    
        if(CurrentLevel >= 0 && CurrentLevel < 3)    
            return Prices[CurrentLevel];    
    }  
      
    // 新增霰弹枪价格  
    if(WeaponType == WEAPON_SHOTGUN)    
    {    
        int Prices[] = {80, 150, 250}; // Lv0->Lv1, Lv1->Lv2, Lv2->Lv3    
        if(CurrentLevel >= 0 && CurrentLevel < 3)    
            return Prices[CurrentLevel];    
    }  
      
    return 0;    
}

void CGameControllerBausur::ProcessGrenadeUpgrade(int ClientId)  
{  
    int CurrentLevel = m_aPlayerWeaponLevels[ClientId][WEAPON_GRENADE];  
    if(CurrentLevel >= 3)  
    {  
        GameServer()->SendChatTarget(ClientId, "榴弹炮已达到最高等级！");  
        return;  
    }  
      
    int Price = GetUpgradePrice(WEAPON_GRENADE, CurrentLevel);  
    if(GetCoins(ClientId) < Price)  
    {  
        char aBuf[128];  
        str_format(aBuf, sizeof(aBuf), "金币不足！需要 %d 金币", Price);  
        GameServer()->SendChatTarget(ClientId, aBuf);  
        return;  
    }  
      

    AddCoins(ClientId, -Price);  
    m_aPlayerWeaponLevels[ClientId][WEAPON_GRENADE]++;  
      
 
    CCharacter *pChr = GameServer()->m_apPlayers[ClientId]->GetCharacter();  
    if(pChr && CurrentLevel == 0)  
    {  
        pChr->GiveWeapon(WEAPON_GRENADE, false, 10);  
    }  
      
    char aBuf[128];  
    str_format(aBuf, sizeof(aBuf), "榴弹炮升级成功！当前等级：𝕃𝕧%s", GetLevelSymbol(m_aPlayerWeaponLevels[ClientId][WEAPON_GRENADE]));  
    GameServer()->SendChatTarget(ClientId, aBuf);  
}

void CGameControllerBausur::SetPlayerWeaponLevel(int ClientId, int WeaponType, int Level)  
{  
    if(ClientId < 0 || ClientId >= MAX_CLIENTS || WeaponType < 0 || WeaponType >= NUM_WEAPONS)  
        return;  
      
    m_aPlayerWeaponLevels[ClientId][WeaponType] = Level;  
      

    if(WeaponType == WEAPON_GRENADE && Level == 1)  
    {  
        CPlayer *pPlayer = GameServer()->m_apPlayers[ClientId];  
        if(pPlayer)  
        {  
            CCharacter *pChr = pPlayer->GetCharacter();  
            if(pChr)  
            {  
                pChr->GiveWeapon(WEAPON_GRENADE, false, 10);  
            }  
        }  
    }  
}  

void CGameControllerBausur::ProcessShotgunUpgrade(int ClientId)    
{    
    int CurrentLevel = m_aPlayerWeaponLevels[ClientId][WEAPON_SHOTGUN];    
    if(CurrentLevel >= 3)    
    {    
        GameServer()->SendChatTarget(ClientId, "霰弹枪已达到最高等级！");    
        return;    
    }    
        
    int Price = GetUpgradePrice(WEAPON_SHOTGUN, CurrentLevel);    
    if(GetCoins(ClientId) < Price)    
    {    
        char aBuf[128];    
        str_format(aBuf, sizeof(aBuf), "金币不足！需要 %d 金币", Price);    
        GameServer()->SendChatTarget(ClientId, aBuf);    
        return;    
    }    
        
    // 扣除金币并升级武器    
    AddCoins(ClientId, -Price);    
    m_aPlayerWeaponLevels[ClientId][WEAPON_SHOTGUN]++;    
        
    // 给予武器（如果还没有）    
    CCharacter *pChr = GameServer()->m_apPlayers[ClientId]->GetCharacter();    
    if(pChr && CurrentLevel == 0)    
    {    
        pChr->GiveWeapon(WEAPON_SHOTGUN, false, 10);    
    }    
        
    char aBuf[128];    
    str_format(aBuf, sizeof(aBuf), "霰弹枪升级成功！当前等级：𝕃𝕧%s", GetLevelSymbol(m_aPlayerWeaponLevels[ClientId][WEAPON_SHOTGUN]));    
    GameServer()->SendChatTarget(ClientId, aBuf);    
}
  
int CGameControllerBausur::GetPlayerWeaponLevel(int ClientId, int WeaponType)  
{  
    if(ClientId < 0 || ClientId >= MAX_CLIENTS || WeaponType < 0 || WeaponType >= NUM_WEAPONS)  
        return 0;  
      
    return m_aPlayerWeaponLevels[ClientId][WeaponType];  
}

void CGameControllerBausur::CheckAllHumansInfected()  
{  
    if(m_GameEnded)  
        return;  
          
  
    if(Server()->Tick() - m_GameStartTick < 2 * Server()->TickSpeed())  
        return;  
          
    int HumanCount = 0;  
    for(int i = 0; i < MAX_CLIENTS; i++)  
    {  
        if(!GameServer()->m_apPlayers[i])  
            continue;  
              
        if(IsHuman(i) && !IsGeneratorBot(i))  
        {  
            HumanCount++;  
        }  
    }  
      
    if(HumanCount == 0)  
    {  
        m_GameEnded = true;  
        GameServer()->SendChat(-1, TEAM_ALL, "所有人类都被感染了！感染者胜利！");  
        EndRound();  
    }  
}

int CGameControllerBausur::GetBlackholeUpgradePrice(int CurrentLevel)  
{  
    if(CurrentLevel >= 3) return -1; // 已满级  
      
    int Prices[] = {100, 150, 200}; // 解锁->Lv1, Lv1->Lv2, Lv2->Lv3  
    if(CurrentLevel >= 0 && CurrentLevel < 3)  
        return Prices[CurrentLevel];  
      
    return 0;  
}  
  
const char* CGameControllerBausur::GetBlackholeNextLevelEffect(int CurrentLevel)  
{  
    if(CurrentLevel >= 3) return "已满级";  
      
    switch(CurrentLevel)  
    {  
        case 0: return "解锁黑洞枪";  
        case 1: return "增加1发弹药";  
        case 2: return "扩大范围+延长时间";  
        default: return "";  
    }  
}

void CGameControllerBausur::SwitchToBlackholeMode(int ClientId)  
{  
    if(!GameServer()->m_apPlayers[ClientId])  
        return;  
          
    // 检查榴弹炮是否已满级  
    if(m_aPlayerWeaponLevels[ClientId][WEAPON_GRENADE] < 3)  
    {  
        GameServer()->SendChatTarget(ClientId, "榴弹炮必须达到满级才能解锁分支！");  
        return;  
    }  
      
    int BlackholeLv = m_aPlayerBranchLevels[ClientId][WEAPON_GRENADE][WEAPON_MODE_BLACKHOLE];  
      
    // 如果是第一次解锁黑洞枪  
    if(BlackholeLv == 0)  
    {  
        int Price = GetBlackholeUpgradePrice(0);  
        if(GetCoins(ClientId) < Price)  
        {  
            char aBuf[128];  
            str_format(aBuf, sizeof(aBuf), "金币不足！解锁黑洞枪需要 %d 金币", Price);  
            GameServer()->SendChatTarget(ClientId, aBuf);  
            return;  
        }  
          
        // 扣除金币并解锁  
        AddCoins(ClientId, -Price);  
        m_aPlayerBranchLevels[ClientId][WEAPON_GRENADE][WEAPON_MODE_BLACKHOLE] = 1;  
        GameServer()->SendChatTarget(ClientId, "成功解锁黑洞枪分支！");  
    }  
      
    // 切换到黑洞枪模式  
    m_aPlayerWeaponModes[ClientId][WEAPON_GRENADE] = WEAPON_MODE_BLACKHOLE;  
      
    // 直接设置弹药为0  
    CCharacter *pChr = GameServer()->m_apPlayers[ClientId]->GetCharacter();  
    if(pChr)  
    {  
        pChr->SetWeaponAmmo(WEAPON_GRENADE, 0);  
    }  
      
    GameServer()->SendChatTarget(ClientId, "已切换到黑洞枪模式！弹药已清零。");  
} 
  
void CGameControllerBausur::SwitchToNormalMode(int ClientId)  
{  
    if(!GameServer()->m_apPlayers[ClientId])  
        return;  
          
    // 切换回普通榴弹炮模式  
    m_aPlayerWeaponModes[ClientId][WEAPON_GRENADE] = WEAPON_MODE_NORMAL;  
      
    // 直接设置弹药为0  
    CCharacter *pChr = GameServer()->m_apPlayers[ClientId]->GetCharacter();  
    if(pChr)  
    {  
        pChr->SetWeaponAmmo(WEAPON_GRENADE, 0);  
    }  
      
    GameServer()->SendChatTarget(ClientId, "已切换回榴弹炮模式！弹药已清零。");  
}
  
void CGameControllerBausur::ProcessBlackholeUpgrade(int ClientId)  
{  
    if(!GameServer()->m_apPlayers[ClientId])  
        return;  
          
    int CurrentLevel = m_aPlayerBranchLevels[ClientId][WEAPON_GRENADE][WEAPON_MODE_BLACKHOLE];  
      
    if(CurrentLevel >= 3)  
    {  
        GameServer()->SendChatTarget(ClientId, "黑洞枪已达到最高等级！");  
        return;  
    }  
      
    if(CurrentLevel == 0)  
    {  
        GameServer()->SendChatTarget(ClientId, "请先解锁黑洞枪分支！");  
        return;  
    }  
      
    int Price = GetBlackholeUpgradePrice(CurrentLevel);  
    if(GetCoins(ClientId) < Price)  
    {  
        char aBuf[128];  
        str_format(aBuf, sizeof(aBuf), "金币不足！需要 %d 金币", Price);  
        GameServer()->SendChatTarget(ClientId, aBuf);  
        return;  
    }  
      
    // 扣除金币并升级  
    AddCoins(ClientId, -Price);  
    m_aPlayerBranchLevels[ClientId][WEAPON_GRENADE][WEAPON_MODE_BLACKHOLE]++;  
      
    // 如果当前是黑洞枪模式，更新弹药  
    if(m_aPlayerWeaponModes[ClientId][WEAPON_GRENADE] == WEAPON_MODE_BLACKHOLE)  
    {  
        CCharacter *pChr = GameServer()->m_apPlayers[ClientId]->GetCharacter();  
        if(pChr)  
        {  
            int NewLevel = m_aPlayerBranchLevels[ClientId][WEAPON_GRENADE][WEAPON_MODE_BLACKHOLE];  
            int NewAmmo = GetBlackholeAmmo(NewLevel);  
            pChr->SetWeaponAmmo(WEAPON_GRENADE, NewAmmo);  
        }  
    }  
      
    char aBuf[128];  
    str_format(aBuf, sizeof(aBuf), "黑洞枪升级成功！当前等级：𝕃𝕧%s",   
        GetLevelSymbol(m_aPlayerBranchLevels[ClientId][WEAPON_GRENADE][WEAPON_MODE_BLACKHOLE]));  
    GameServer()->SendChatTarget(ClientId, aBuf);  
}  
  
int CGameControllerBausur::GetBlackholeAmmo(int Level)  
{  
    switch(Level)  
    {  
        case 1: return 1;  // Lv1: 1发弹药  
        case 2: return 2;  // Lv2: 2发弹药    
        case 3: return 2;  // Lv3: 2发弹药（范围和时间增强）  
        default: return 1;  
    }  
}

bool CGameControllerBausur::FireBlackhole(CCharacter &Character, vec2 &Direction, vec2 &MouseTarget, vec2 &ProjStartPos)  
{  
    int ClientId = Character.GetPlayer()->GetCid();  
    int BlackholeLv = m_aPlayerBranchLevels[ClientId][WEAPON_GRENADE][WEAPON_MODE_BLACKHOLE];  
      
    // 检查弹药  
    if(Character.GetWeaponAmmo(WEAPON_GRENADE) <= 0)  
        return false;  
      
    // 创建黑洞实体，位置在鼠标指向的地方  
    vec2 BlackholePos = vec2(Character.GetPos().x + MouseTarget.x, Character.GetPos().y + MouseTarget.y);  
      
    // 根据等级调整参数  
    int Lifetime = (BlackholeLv >= 3) ? 8 * Server()->TickSpeed() : 5 * Server()->TickSpeed();  
    float Range = (BlackholeLv >= 3) ? 700.0f : 500.0f;  
      
    // 创建黑洞实体  
    new CBausurBlackhole(&GameServer()->m_World, BlackholePos, ClientId, Lifetime, Range); 
      
    // 播放声音效果  
    GameServer()->CreateSound(Character.GetPos(), SOUND_HOOK_LOOP, Character.TeamMask());  
      
    // 消耗弹药  
    Character.SetWeaponAmmo(WEAPON_GRENADE, Character.GetWeaponAmmo(WEAPON_GRENADE) - 1);  
      
    return true; // 阻止默认武器处理  
}

bool CGameControllerBausur::IsBlackholeMode(int ClientId)  
{  
    if(ClientId < 0 || ClientId >= MAX_CLIENTS)  
        return false;  
      
    return m_aPlayerWeaponModes[ClientId][WEAPON_GRENADE] == WEAPON_MODE_BLACKHOLE;  
}

bool CGameControllerBausur::IsLandmineMode(int ClientId)    
{    
    if(ClientId < 0 || ClientId >= MAX_CLIENTS)    
        return false;    
        
    return m_aPlayerWeaponModes[ClientId][WEAPON_GRENADE] == WEAPON_MODE_LANDMINE;    
}  
  
int CGameControllerBausur::GetMaxLandmines(int Level)  
{  
    switch(Level)  
    {  
        case 1: return 3;  // Lv1: 最多3个地雷  
        case 2: return 5;  // Lv2: 最多5个地雷    
        case 3: return 5;  // Lv3: 最多5个地雷（爆炸范围增强）  
        default: return 3;  
    }  
}  
  
int CGameControllerBausur::GetLandmineUpgradePrice(int CurrentLevel)  
{  
    switch(CurrentLevel)  
    {  
        case 0: return 100; // 解锁价格  
        case 1: return 150; // Lv1->Lv2  
        case 2: return 200; // Lv2->Lv3  
        default: return -1; // 已满级  
    }  
}  
  
const char* CGameControllerBausur::GetLandmineNextLevelEffect(int CurrentLevel)  
{  
    switch(CurrentLevel)  
    {  
        case 0: return "解锁地雷枪";  
        case 1: return "增加2个地雷(最多5个)";  
        case 2: return "爆炸范围+50%";  
        default: return "已满级";  
    }  
}

bool CGameControllerBausur::FireLandmine(CCharacter &Character, vec2 &Direction, vec2 &MouseTarget, vec2 &ProjStartPos)  
{  
    int ClientId = Character.GetPlayer()->GetCid();  
    int LandmineLevel = m_aPlayerBranchLevels[ClientId][WEAPON_GRENADE][WEAPON_MODE_LANDMINE];  
      
    Character.SetReloadTimer(Server()->TickSpeed() / 2);  
      
    // 清理已销毁的地雷 
    for(int i = (int)m_vpPlayerLandmines[ClientId].size() - 1; i >= 0; i--)  
    {  
        CBausurLandmine* pLandmine = m_vpPlayerLandmines[ClientId][i];  
        if(!pLandmine || pLandmine->IsMarkedForDestroy())  
        {  
            m_vpPlayerLandmines[ClientId].erase(m_vpPlayerLandmines[ClientId].begin() + i);  
        }  
    }  
      
    // 检查地雷回收
    vec2 PlayerPos = Character.GetPos();  
    const float RecycleRange = 64.0f;  
      
    for(int i = (int)m_vpPlayerLandmines[ClientId].size() - 1; i >= 0; i--)  
    {  
        CBausurLandmine* pLandmine = m_vpPlayerLandmines[ClientId][i];  
        if(pLandmine && distance(PlayerPos, pLandmine->GetPos()) <= RecycleRange)  
        {  
            pLandmine->Reset();  
            m_vpPlayerLandmines[ClientId].erase(m_vpPlayerLandmines[ClientId].begin() + i);  
              
            UpdateLandmineAmmo(ClientId);  
            GameServer()->SendChatTarget(ClientId, "地雷已回收！");  
            GameServer()->CreateSound(PlayerPos, SOUND_PICKUP_ARMOR, Character.TeamMask());  
              
            return true;  
        }  
    }  
      
    // 检查数量限制  
    int CurrentLandmines = (int)m_vpPlayerLandmines[ClientId].size();  
    int MaxLandmines = GetMaxLandmines(LandmineLevel);  
      
    if(CurrentLandmines >= MaxLandmines)  
    {  
        char aBuf[128];  
        str_format(aBuf, sizeof(aBuf), "地雷数量已达上限！当前: %d/%d", CurrentLandmines, MaxLandmines);  
        GameServer()->SendChatTarget(ClientId, aBuf);  
        UpdateLandmineAmmo(ClientId);  
        return true;  
    }  
      
    // 发射新地雷  
    vec2 InitialVelocity = Direction * 15.0f;  
    CBausurLandmine *pLandmine = new CBausurLandmine(&GameServer()->m_World, ProjStartPos, ClientId, LandmineLevel, InitialVelocity);  
    m_vpPlayerLandmines[ClientId].push_back(pLandmine);  
      
    UpdateLandmineAmmo(ClientId);  
    GameServer()->CreateSound(Character.GetPos(), SOUND_GRENADE_FIRE, Character.TeamMask());  
      
    return true;  
}

void CGameControllerBausur::SwitchToLandmineMode(int ClientId)  
{  
    if(!GameServer()->m_apPlayers[ClientId])  
        return;  
          
    // 检查榴弹炮是否已满级  
    if(m_aPlayerWeaponLevels[ClientId][WEAPON_GRENADE] < 3)  
    {  
        GameServer()->SendChatTarget(ClientId, "榴弹炮必须达到满级才能解锁分支！");  
        return;  
    }  
      
    int LandmineLv = m_aPlayerBranchLevels[ClientId][WEAPON_GRENADE][WEAPON_MODE_LANDMINE];  
      
    // 如果是第一次解锁地雷枪  
    if(LandmineLv == 0)  
    {  
        int Price = GetLandmineUpgradePrice(0);  
        if(GetCoins(ClientId) < Price)  
        {  
            char aBuf[128];  
            str_format(aBuf, sizeof(aBuf), "金币不足！解锁地雷枪需要 %d 金币", Price);  
            GameServer()->SendChatTarget(ClientId, aBuf);  
            return;  
        }  
          
        // 扣除金币并解锁  
        AddCoins(ClientId, -Price);  
        m_aPlayerBranchLevels[ClientId][WEAPON_GRENADE][WEAPON_MODE_LANDMINE] = 1;  
        GameServer()->SendChatTarget(ClientId, "成功解锁地雷枪分支！");  
    }  
      
    // 切换到地雷枪模式  
    m_aPlayerWeaponModes[ClientId][WEAPON_GRENADE] = WEAPON_MODE_LANDMINE;  
      

    CCharacter *pChr = GameServer()->m_apPlayers[ClientId]->GetCharacter();  
    if(pChr)  
    {  
        pChr->SetWeaponAmmo(WEAPON_GRENADE, 1);  
    }  
    UpdateLandmineAmmo(ClientId);
    GameServer()->SendChatTarget(ClientId, "已切换到地雷枪模式！");  
}

void CGameControllerBausur::ProcessLandmineUpgrade(int ClientId)  
{  
    if(!GameServer()->m_apPlayers[ClientId])  
        return;  
          
    int CurrentLevel = m_aPlayerBranchLevels[ClientId][WEAPON_GRENADE][WEAPON_MODE_LANDMINE];  
      
    if(CurrentLevel >= 3)  
    {  
        GameServer()->SendChatTarget(ClientId, "地雷枪已达到最高等级！");  
        return;  
    }  
      
    if(CurrentLevel == 0)  
    {  
        GameServer()->SendChatTarget(ClientId, "请先解锁地雷枪分支！");  
        return;  
    }  
      
    int Price = GetLandmineUpgradePrice(CurrentLevel);  
    if(GetCoins(ClientId) < Price)  
    {  
        char aBuf[128];  
        str_format(aBuf, sizeof(aBuf), "金币不足！需要 %d 金币", Price);  
        GameServer()->SendChatTarget(ClientId, aBuf);  
        return;  
    }  
      
    // 扣除金币并升级  
    AddCoins(ClientId, -Price);  
    m_aPlayerBranchLevels[ClientId][WEAPON_GRENADE][WEAPON_MODE_LANDMINE]++;  
      
    char aBuf[128];  
    str_format(aBuf, sizeof(aBuf), "地雷枪升级成功！当前等级：𝕃𝕧%s",   
        GetLevelSymbol(m_aPlayerBranchLevels[ClientId][WEAPON_GRENADE][WEAPON_MODE_LANDMINE]));  
    GameServer()->SendChatTarget(ClientId, aBuf);  
}

void CGameControllerBausur::UpdateLandmineAmmo(int ClientId)  
{  
    if(!GameServer()->m_apPlayers[ClientId])  
        return;  
          
    CCharacter *pChr = GameServer()->m_apPlayers[ClientId]->GetCharacter();  
    if(!pChr || m_aPlayerWeaponModes[ClientId][WEAPON_GRENADE] != WEAPON_MODE_LANDMINE)  
        return;  
          
    int LandmineLevel = m_aPlayerBranchLevels[ClientId][WEAPON_GRENADE][WEAPON_MODE_LANDMINE];  
    int MaxLandmines = GetMaxLandmines(LandmineLevel);  
    int CurrentLandmines = (int)m_vpPlayerLandmines[ClientId].size();  
    int AvailableLandmines = MaxLandmines - CurrentLandmines;  
      
    pChr->SetWeaponAmmo(WEAPON_GRENADE, AvailableLandmines);  
}

bool CGameControllerBausur::IsGhost(int ClientId)    
{    
    if(ClientId < 0 || ClientId >= MAX_CLIENTS)    
        return false;    
    return m_aPlayerTeams[ClientId] == EPlayerTeam::GHOST;    
}  
  
// 将玩家设置为幽灵状态  
void CGameControllerBausur::SetPlayerGhost(int ClientId)    
{    
    // 清理玩家的炮台  
    for(auto pTurret : m_vpPlayerTurrets[ClientId])    
    {    
        if(pTurret)    
            pTurret->Reset();    
    }    
    m_vpPlayerTurrets[ClientId].clear();    
    m_aPlayerTurretCount[ClientId] = 0;
    if(ClientId >= 0 && ClientId < MAX_CLIENTS)    
    {    
        // 保存原始状态（如果还没保存的话）  
        if(str_length(m_aPlayerOriginalSkin[ClientId]) == 0)  
        {  
            SavePlayerOriginalState(ClientId);  
        }  
          
        m_aPlayerTeams[ClientId] = EPlayerTeam::GHOST;  
          
        if(CPlayer *pPlayer = GameServer()->m_apPlayers[ClientId])    
        {    
            if(CCharacter *pChr = pPlayer->GetCharacter())    
            {    
                // 设置幽灵属性  
                pChr->GiveWeapon(WEAPON_HAMMER, false, -1); // 只给锤子  
                pChr->GiveWeapon(WEAPON_GUN, true); // 移除枪  
                pChr->SetActiveWeapon(WEAPON_HAMMER);  
                SetGhostSkin(pPlayer); // 设置幽灵皮肤  
                  
                GameServer()->SendChatTarget(ClientId, "你变成了幽灵！可以辅助队友但无法造成伤害。");  
            }    
        }    
    }    
}

void CGameControllerBausur::SetGhostSkin(CPlayer *pPlayer)    
{    
    if(!pPlayer) return;    
    CCharacter *pChr = pPlayer->GetCharacter();     
    if(!pChr) return;    
        
    // 设置幽灵皮肤  
    str_copy(pChr->GetPlayer()->m_TeeInfos.m_aSkinName, "ghost",   
             sizeof(pChr->GetPlayer()->m_TeeInfos.m_aSkinName));    
        
    pChr->GetPlayer()->m_TeeInfos.m_UseCustomColor = true;    
    pChr->GetPlayer()->m_TeeInfos.m_ColorBody = 0xFFFFFF; // 白色身体    
    pChr->GetPlayer()->m_TeeInfos.m_ColorFeet = 0xFFFFFF; // 白色脚部  
}

void CGameControllerBausur::HandleGhostHammerHit(int GhostId, int TargetId)  
{  
    if(!IsGhost(GhostId) || GhostId < 0 || GhostId >= MAX_CLIENTS || TargetId < 0 || TargetId >= MAX_CLIENTS)  
        return;  
          
    // 检查冷却时间  
    if(IsGhostHammerOnCooldown(GhostId))  
    {  
        GameServer()->SendChatTarget(GhostId, "锤击冷却中...");  
        return;  
    }  
      
    // 设置冷却时间  
    m_aGhostHammerCooldown[GhostId] = Server()->Tick();  
      
    CPlayer *pTarget = GameServer()->m_apPlayers[TargetId];  
    if(!pTarget || !pTarget->GetCharacter())  
        return;  
          
    CCharacter *pTargetChr = pTarget->GetCharacter();  
      
    // 根据目标类型施加不同效果  
    if(IsInfected(TargetId))  
    {  
        // 使用新的减速系统而不是冻结  
        SetPlayerSlowed(TargetId, 5 * Server()->TickSpeed(), 0.5f);
        GameServer()->SendChatTarget(GhostId, "成功减速僵尸！");  
        GameServer()->SendChatTarget(TargetId, "被幽灵减速了！");  
    }  
    else if(IsHuman(TargetId))  
    {  
        // 对人类给予护盾（只加1点）  
        int CurrentArmor = pTargetChr->GetArmor();  
        pTargetChr->SetArmor(minimum(10, CurrentArmor + 1));  
        GameServer()->SendChatTarget(GhostId, "成功给予队友护盾！");  
        GameServer()->SendChatTarget(TargetId, "幽灵给了你护盾！");  
    }  
}
  
// 检查幽灵锤击是否在冷却中  
bool CGameControllerBausur::IsGhostHammerOnCooldown(int ClientId)  
{  
    if(ClientId < 0 || ClientId >= MAX_CLIENTS)  
        return true;  
          
    return (Server()->Tick() - m_aGhostHammerCooldown[ClientId]) < (10 * Server()->TickSpeed());  
}

void CGameControllerBausur::SetGhostHammerCooldown(int ClientId)  
{  
    if(ClientId >= 0 && ClientId < MAX_CLIENTS)  
    {  
        m_aGhostHammerCooldown[ClientId] = Server()->Tick();  
    }  
}

void CGameControllerBausur::SetPlayerSlowed(int ClientId, int Duration, float Factor)  
{  
    if(ClientId >= 0 && ClientId < MAX_CLIENTS)  
    {  
        m_aPlayerSlowedTime[ClientId] = Duration;  
        m_aPlayerSlowedFactor[ClientId] = Factor;  
          
        // 发送减速开始消息  
        GameServer()->SendChatTarget(ClientId, "你被减速了！");  
    }  
}  
  
// 检查玩家是否处于减速状态  
bool CGameControllerBausur::IsPlayerSlowed(int ClientId)  
{  
    if(ClientId >= 0 && ClientId < MAX_CLIENTS)  
    {  
        return m_aPlayerSlowedTime[ClientId] > 0;  
    }  
    return false;  
}  
  
  
void CGameControllerBausur::UpdateSlowedPlayers()  
{  
    for(int i = 0; i < MAX_CLIENTS; i++)  
    {  
        if(m_aPlayerSlowedTime[i] > 0)  
        {  
            m_aPlayerSlowedTime[i]--;  
              
            CPlayer *pPlayer = GameServer()->m_apPlayers[i];  
            if(pPlayer && pPlayer->GetCharacter())  
            {  
                CCharacter *pChr = pPlayer->GetCharacter();  
            
                vec2 Vel = pChr->GetVel();  
                pChr->SetVelocity(Vel * m_aPlayerSlowedFactor[i]);  
            }  
              
          
            if(m_aPlayerSlowedTime[i] <= 0)  
            {  
                m_aPlayerSlowedFactor[i] = 1.0f;   
                GameServer()->SendChatTarget(i, "减速效果消失了！");  
            }  
        }  
    }  
}

void CGameControllerBausur::SavePlayerOriginalState(int ClientId)  
{  
    if(ClientId >= 0 && ClientId < MAX_CLIENTS)  
    {  
        CPlayer *pPlayer = GameServer()->m_apPlayers[ClientId];  
        if(pPlayer)  
        {  
            // 保存原始皮肤  
            str_copy(m_aPlayerOriginalSkin[ClientId],   
                     pPlayer->m_TeeInfos.m_aSkinName,   
                     sizeof(m_aPlayerOriginalSkin[ClientId]));  
              
            // 保存原始金币数量  
            m_aPlayerOriginalCoins[ClientId] = GetCoins(ClientId);  
        }  
    }  
}  
  
// 恢复玩家原始皮肤  
void CGameControllerBausur::RestorePlayerOriginalSkin(int ClientId)  
{  
    if(ClientId >= 0 && ClientId < MAX_CLIENTS)  
    {  
        CPlayer *pPlayer = GameServer()->m_apPlayers[ClientId];  
        if(pPlayer && pPlayer->GetCharacter())  
        {  
            // 恢复原始皮肤  
            str_copy(pPlayer->m_TeeInfos.m_aSkinName,   
                     m_aPlayerOriginalSkin[ClientId],   
                     sizeof(pPlayer->m_TeeInfos.m_aSkinName));  
              
            // 重置颜色为默认  
            pPlayer->m_TeeInfos.m_UseCustomColor = false;  
        }  
    }  
}  
  
// 重置玩家武器等级  
void CGameControllerBausur::ResetPlayerWeaponLevels(int ClientId)  
{  
    if(ClientId >= 0 && ClientId < MAX_CLIENTS)  
    {  
        for(int i = 0; i < NUM_WEAPONS; i++)  
        {  
            SetPlayerWeaponLevel(ClientId, i, 0);  
        }  
          
        // 重置武器模式和分支等级  
        for(int j = 0; j < NUM_WEAPONS; j++)  
        {  
            m_aPlayerWeaponModes[ClientId][j] = WEAPON_MODE_NORMAL;  
            for(int k = 0; k < 4; k++)  
            {  
                m_aPlayerBranchLevels[ClientId][j][k] = 0;  
            }  
        }  
    }  
}  
  
// 复活幽灵玩家  
void CGameControllerBausur::ReviveGhostPlayer(int ClientId)  
{  
    if(ClientId >= 0 && ClientId < MAX_CLIENTS && IsGhost(ClientId))  
    {  
        // 设置为人类状态  
        m_aPlayerTeams[ClientId] = EPlayerTeam::HUMAN;  
          
        // 恢复原始皮肤  
        RestorePlayerOriginalSkin(ClientId);  
          
        // 金币减半惩罚  
        int CurrentCoins = GetCoins(ClientId);  
        ResetCoins(ClientId);  
        AddCoins(ClientId, CurrentCoins / 2);  
          
        // 重置武器等级  
        ResetPlayerWeaponLevels(ClientId);  
          
        // 传送到基地  
        TeleportPlayerToBase(ClientId);  
          
        // 发送复活消息  
        GameServer()->SendChatTarget(ClientId, "你已复活！金币减半，武器等级重置。");  
          
        char aBuf[256];  
        str_format(aBuf, sizeof(aBuf), "%s 复活了！", Server()->ClientName(ClientId));  
        GameServer()->SendPriorityBroadcast(aBuf, -1, 2, 2);  
    }  
}

void CGameControllerBausur::TeleportPlayerToBase(int ClientId)  
{  
    if(ClientId >= 0 && ClientId < MAX_CLIENTS && !m_vBasePositions.empty())  
    {  
        CPlayer *pPlayer = GameServer()->m_apPlayers[ClientId];  
        if(pPlayer && pPlayer->GetCharacter())  
        {  
            // 选择第一个基地位置  
            vec2 BasePos = m_vBasePositions[0];  
            pPlayer->GetCharacter()->SetPosition(BasePos);   
              
            // 重新给予基础装备  
            CCharacter *pChr = pPlayer->GetCharacter();  
            pChr->GiveWeapon(WEAPON_HAMMER, false, -1);  
            pChr->GiveWeapon(WEAPON_GUN, false, 10);  
            pChr->SetActiveWeapon(WEAPON_GUN);  
        }  
    }  
}

void CGameControllerBausur::ProcessRevivePotionPurchase(int ClientId)  
{  
    if(!IsGhost(ClientId))  
    {  
        GameServer()->SendChatTarget(ClientId, "只有幽灵可以购买显影剂！");  
        return;  
    }  
      
    // 检查是否已使用过  
    if(m_aPlayerUsedRevivePotion[ClientId])  
    {  
        GameServer()->SendChatTarget(ClientId, "你已经使用过显影剂了！");  
        return;  
    }  
      
    const int REVIVE_POTION_PRICE = 1000;  
      
    // 检查金币是否足够  
    if(GetCoins(ClientId) < REVIVE_POTION_PRICE)  
    {  
        char aBuf[128];  
        str_format(aBuf, sizeof(aBuf), "金币不足！显影剂需要 %d 金币", REVIVE_POTION_PRICE);  
        GameServer()->SendChatTarget(ClientId, aBuf);  
        return;  
    }  
      
    // 扣除金币并使用显影剂  
    AddCoins(ClientId, -REVIVE_POTION_PRICE);  
    m_aPlayerUsedRevivePotion[ClientId] = true;  
      
    // 立即复活且无惩罚  
    ReviveGhostPlayerWithoutPenalty(ClientId);  
      
    GameServer()->SendChatTarget(ClientId, "成功使用显影剂！立即复活且无惩罚！");  
}  
  
// 无惩罚复活幽灵玩家  
void CGameControllerBausur::ReviveGhostPlayerWithoutPenalty(int ClientId)  
{  
    if(ClientId >= 0 && ClientId < MAX_CLIENTS && IsGhost(ClientId))  
    {  
        // 设置为人类状态  
        m_aPlayerTeams[ClientId] = EPlayerTeam::HUMAN;  
          
        // 恢复原始皮肤（无惩罚）  
        RestorePlayerOriginalSkin(ClientId);  
          
        // 不减少金币，不重置武器等级  
          
        // 传送到基地  
        TeleportPlayerToBase(ClientId);  
          
        // 发送复活消息  
        GameServer()->SendChatTarget(ClientId, "显影剂复活成功！");  
          
        char aBuf[256];  
        str_format(aBuf, sizeof(aBuf), "%s 使用显影剂复活了！", Server()->ClientName(ClientId));  
        GameServer()->SendPriorityBroadcast(aBuf, -1, 2, 2);  
    }  
}

void CGameControllerBausur::ProcessTotemPurchase(int ClientId)  
{  
    // 设置玩家拥有图腾  
    m_aPlayerHasTotem[ClientId] = true;  
      
    GameServer()->SendChatTarget(ClientId, "成功购买不死图腾！当你即将死亡时将自动触发。");  
}

void CGameControllerBausur::TriggerTotemEffect(int ClientId)  
{  
    if(ClientId < 0 || ClientId >= MAX_CLIENTS)  
        return;  
          
    // 标记图腾已使用  
    m_aPlayerUsedTotem[ClientId] = true;  
      
    // 启动5秒无敌状态  
    m_aPlayerTotemInvincible[ClientId] = true;  
    m_aPlayerTotemInvincibleEnd[ClientId] = Server()->Tick() + TOTEM_INVINCIBLE_DURATION;  
      
    // 发送进度消息  
    char aBuf[128];  
    str_format(aBuf, sizeof(aBuf), "%s 达成进度:「超越生死」", Server()->ClientName(ClientId));  
    GameServer()->SendChat(-1, TEAM_ALL, aBuf);  
      

      
 
    if(IsPlayerInBaseRange(ClientId))  
    {  
        ShowVoteShopToPlayer(ClientId);  
    }  
}

void CGameControllerBausur::UpdateTotemInvincibility()  
{  
    for(int i = 0; i < MAX_CLIENTS; i++)  
    {  
        if(!GameServer()->m_apPlayers[i] || !m_aPlayerTotemInvincible[i])  
            continue;  
              
        if(Server()->Tick() >= m_aPlayerTotemInvincibleEnd[i])  
        {  
            // 无敌状态结束  
            m_aPlayerTotemInvincible[i] = false;  
            GameServer()->SendChatTarget(i, "无敌状态已结束");  
        }  
        else  
        {  
            // 生成粒子特效  
            if(CCharacter *pChr = GameServer()->GetPlayerChar(i))  
            {  
                // 每4个tick生成一次特效，避免过于密集  
                if(Server()->Tick() % 4 == 0)  
                {  
                    // 在角色周围生成死亡粒子特效作为无敌指示  
                    GameServer()->CreateDeath(pChr->GetPos(), i, -1);  
                }  
            }  
        }  
    }  
}

bool CGameControllerBausur::FireDragonBreath(CCharacter &Character, vec2 &Direction, vec2 &MouseTarget, vec2 &ProjStartPos)  
{  
    int ClientId = Character.GetPlayer()->GetCid();  
    int DragonBreathLevel = m_aPlayerBranchLevels[ClientId][WEAPON_SHOTGUN][WEAPON_MODE_DRAGONBREATH];  
      
    // 消耗弹药  
    Character.SetWeaponAmmo(WEAPON_SHOTGUN, Character.GetWeaponAmmo(WEAPON_SHOTGUN) - 1);  
      
    // 创建龙息弹丸（使用CVanillaProjectile，添加特殊标记）  
    int ShotSpread = 2;  
    for(int i = -ShotSpread; i <= ShotSpread; ++i)  
    {  
        float Spreading[] = {-0.185f, -0.070f, 0, 0.070f, 0.185f};  
        float Angle = angle(Direction);  
        Angle += Spreading[i + 2];  
        float v = 1 - (absolute(i) / (float)ShotSpread);  
        float Speed = mix((float)GameServer()->Tuning()->m_ShotgunSpeeddiff, 1.0f, v);  
          
        // 创建带燃烧标记的弹丸  
        CVanillaProjectile *pProj = new CVanillaProjectile(  
            Character.GameWorld(),  
            WEAPON_SHOTGUN,  
            ClientId,  
            ProjStartPos,  
            direction(Angle) * Speed,  
            (int)(Server()->TickSpeed() * GameServer()->Tuning()->m_ShotgunLifetime),  
            false, false, -1,  
            vec2(cosf(Angle), sinf(Angle)) * Speed  
        );  
        
        // 设置龙息弹标记（新增的关键步骤）  
        pProj->SetDragonBreath(true, DragonBreathLevel); 
    }  
      
    // 设置冷却时间  
    Character.SetReloadTimer((int)(GameServer()->Tuning()->m_ShotgunFireDelay * Server()->TickSpeed() / 1000.0f));  
      
    GameServer()->CreateSound(Character.m_Pos, SOUND_SHOTGUN_FIRE);  
    return true;  
}

void CGameControllerBausur::SetPlayerBurning(int ClientId, int Duration, int Owner)
{
	// 参数有效性检查
	if(ClientId < 0 || ClientId >= MAX_CLIENTS)
	{
		return;
	}

	// 检查目标玩家是否存在
	CPlayer *pPlayer = GameServer()->m_apPlayers[ClientId];
	if(!pPlayer)
	{
		return;
	}

	// 检查目标角色是否存在并且有效
	CCharacter *pChar = pPlayer->GetCharacter();
	if(!pChar || !pChar->IsAlive())
	{
		return;
	}

	// 只对僵尸bot生效
	if(!IsZombieBot(ClientId))
	{
		return;
	}

	CPlayer *pOwnerPlayer = GameServer()->m_apPlayers[Owner];

	m_aPlayerBurnStatus[ClientId].m_IsBurning = true;
	m_aPlayerBurnStatus[ClientId].m_BurnStartTick = Server()->Tick();
	m_aPlayerBurnStatus[ClientId].m_BurnDuration = Duration * Server()->TickSpeed();
	m_aPlayerBurnStatus[ClientId].m_LastDamageTick = Server()->Tick();
	m_aPlayerBurnStatus[ClientId].m_SpreadCooldownTick = 0;
	m_aPlayerBurnStatus[ClientId].m_Owner = Owner;

	// 现在可以安全地获取角色位置
	vec2 CharPos = pChar->GetPos();
	CreateBurnEffect(CharPos);
}
  
void CGameControllerBausur::UpdateBurningPlayers()
{
	int CurrentTick = Server()->Tick();

	for(int i = 0; i < MAX_CLIENTS; i++)
	{
		if(!m_aPlayerBurnStatus[i].m_IsBurning)
			continue;

		// 调试输出：燃烧状态检查


		CPlayer *pPlayer = GameServer()->m_apPlayers[i];
		if(!pPlayer)
		{

			m_aPlayerBurnStatus[i].m_IsBurning = false;
			continue;
		}

		CCharacter *pChar = pPlayer->GetCharacter();
		if(!pChar)
		{

			m_aPlayerBurnStatus[i].m_IsBurning = false;
			continue;
		}

		// 使用IsAlive()检查角色状态
		if(!pChar->IsAlive())
		{

			m_aPlayerBurnStatus[i].m_IsBurning = false;
			continue;
		}

		// 检查燃烧是否结束
		int BurnElapsed = CurrentTick - m_aPlayerBurnStatus[i].m_BurnStartTick;
		if(BurnElapsed >= m_aPlayerBurnStatus[i].m_BurnDuration)
		{


			m_aPlayerBurnStatus[i].m_IsBurning = false;
			continue;
		}





		if(CurrentTick - m_aPlayerBurnStatus[i].m_LastDamageTick >= Server()->TickSpeed())
		{

			// 在造成伤害前保存位置和血量
			vec2 CharPos = pChar->GetPos();
			int OldHealth = pChar->Health();

			// 验证Owner有效性
			int ValidOwner = m_aPlayerBurnStatus[i].m_Owner;
			if(ValidOwner < 0 || ValidOwner >= MAX_CLIENTS)
			{

				ValidOwner = 0;
			}

	
			pChar->TakeDamage(vec2(0,0), 2, ValidOwner, WEAPON_WORLD);
			m_aPlayerBurnStatus[i].m_LastDamageTick = CurrentTick;


			int NewHealth = pChar->Health();
			int ActualDamage = OldHealth - NewHealth;


			// 伤害后立即创建燃烧效果，使用保存的位置
			CreateBurnEffect(CharPos);
		}

		// 持续生成燃烧效果（每6个tick生成一次，约8.3次/秒）
		if(CurrentTick % 6 == 0 && rand() % 3 == 0) // 33%概率，实际约2.8次/秒
		{

			if(pChar->IsAlive())
			{
				CreateBurnEffect(pChar->GetPos());
			}
		}

		// 更新传播冷却
		if(m_aPlayerBurnStatus[i].m_SpreadCooldownTick > 0)
		{
			m_aPlayerBurnStatus[i].m_SpreadCooldownTick--;
		}

		// 检查传播逻辑（如果需要）
		if(m_aPlayerBurnStatus[i].m_SpreadCooldownTick == 0)
		{
			// 寻找附近的僵尸进行传播
			for(int j = 0; j < MAX_CLIENTS; j++)
			{
				if(j == i || !IsZombieBot(j) || m_aPlayerBurnStatus[j].m_IsBurning)
					continue;

				CPlayer *pTargetPlayer = GameServer()->m_apPlayers[j];
				if(!pTargetPlayer || !pTargetPlayer->GetCharacter())
					continue;

				float Distance = distance(pChar->GetPos(), pTargetPlayer->GetCharacter()->GetPos());
				if(Distance <= 64.0f) // 接触范围
				{

					int DragonBreathLevel = 1; 
					if(m_aPlayerBurnStatus[i].m_Owner >= 0 && m_aPlayerBurnStatus[i].m_Owner < MAX_CLIENTS)
					{
						DragonBreathLevel = m_aPlayerBranchLevels[m_aPlayerBurnStatus[i].m_Owner][WEAPON_SHOTGUN][WEAPON_MODE_DRAGONBREATH];
					}

					int SpreadChance = (DragonBreathLevel >= 3) ? 50 : 35;
					if(rand() % 100 < SpreadChance)
					{
						int BurnDuration = (DragonBreathLevel >= 2) ? 5 : 3;
						SetPlayerBurning(j, BurnDuration, m_aPlayerBurnStatus[i].m_Owner);

						// 设置传播冷却
						m_aPlayerBurnStatus[i].m_SpreadCooldownTick = Server()->TickSpeed(); // 1秒冷却
						break; // 一次只传播给一个目标
					}
				}
			}
		}
	}
}

void CGameControllerBausur::TrySpreadBurn(int BurningClientId, int TargetClientId, int Level)  
{  
    if(!CanSpreadBurn(BurningClientId, TargetClientId))  
        return;  
          
    // 计算传播概率  
    int SpreadChance = (Level >= 3) ? 50 : 35; // Lv3: 50%, 其他: 35%  
      
    if(rand() % 100 < SpreadChance)  
    {  
        // 获取燃烧持续时间  
        int BurnDuration = (Level >= 2) ? 5 : 3; // Lv2+: 5秒, Lv1: 3秒  
          
        SetPlayerBurning(TargetClientId, BurnDuration, m_aPlayerBurnStatus[BurningClientId].m_Owner);  
          
        // 设置传播冷却  
        m_aPlayerBurnStatus[BurningClientId].m_SpreadCooldownTick = Server()->TickSpeed(); // 1秒冷却  
    }  
}  
  
bool CGameControllerBausur::CanSpreadBurn(int BurningClientId, int TargetClientId)  
{  
    // 检查传播冷却  
    if(m_aPlayerBurnStatus[BurningClientId].m_SpreadCooldownTick > 0)  
        return false;  
          
    // 检查目标是否已经在燃烧  
    if(m_aPlayerBurnStatus[TargetClientId].m_IsBurning)  
        return false;  
          
    // 检查目标是否是僵尸bot  
    if(!IsZombieBot(TargetClientId))  
        return false;  
          
    // 检查距离（接触范围）  
    CPlayer *pBurning = GameServer()->m_apPlayers[BurningClientId];  
    CPlayer *pTarget = GameServer()->m_apPlayers[TargetClientId];  
      
    if(!pBurning || !pTarget || !pBurning->GetCharacter() || !pTarget->GetCharacter())  
        return false;  
          
    float Distance = distance(pBurning->GetCharacter()->GetPos(), pTarget->GetCharacter()->GetPos());  
    return Distance <= 64.0f; // 接触范围64像素  
}

int CGameControllerBausur::GetDragonBreathUpgradePrice(int CurrentLevel)  
{  
    if(CurrentLevel >= 3) return -1; // 已满级  
      
    int Prices[] = {100, 150, 200}; // 解锁->Lv1, Lv1->Lv2, Lv2->Lv3  
    if(CurrentLevel >= 0 && CurrentLevel < 3)  
        return Prices[CurrentLevel];  
      
    return 0;  
}  
  
const char* CGameControllerBausur::GetDragonBreathNextLevelEffect(int CurrentLevel)  
{  
    if(CurrentLevel >= 3) return "已满级";  
      
    switch(CurrentLevel)  
    {  
        case 0: return "解锁龙息弹";  
        case 1: return "燃烧时间延长至5秒";  
        case 2: return "传播概率提升至50%";  
        default: return "";  
    }  
}

void CGameControllerBausur::SwitchToDragonBreathMode(int ClientId)  
{  
    if(!GameServer()->m_apPlayers[ClientId])  
        return;  
      
    // 检查霰弹枪是否已满级  
    if(m_aPlayerWeaponLevels[ClientId][WEAPON_SHOTGUN] < 3)  
    {  
        GameServer()->SendChatTarget(ClientId, "霰弹枪必须达到满级才能解锁分支！");  
        return;  
    }  
      
    int DragonBreathLv = m_aPlayerBranchLevels[ClientId][WEAPON_SHOTGUN][WEAPON_MODE_DRAGONBREATH];  
      
    // 如果是第一次解锁龙息弹  
    if(DragonBreathLv == 0)  
    {  
        int Price = GetDragonBreathUpgradePrice(0);  
        if(GetCoins(ClientId) < Price)  
        {  
            char aBuf[128];  
            str_format(aBuf, sizeof(aBuf), "金币不足！解锁龙息弹需要 %d 金币", Price);  
            GameServer()->SendChatTarget(ClientId, aBuf);  
            return;  
        }  
          
        // 扣除金币并解锁  
        AddCoins(ClientId, -Price);  
        m_aPlayerBranchLevels[ClientId][WEAPON_SHOTGUN][WEAPON_MODE_DRAGONBREATH] = 1;  
        GameServer()->SendChatTarget(ClientId, "成功解锁龙息弹分支！");  
    }  
      
    // 切换到龙息弹模式  
    m_aPlayerWeaponModes[ClientId][WEAPON_SHOTGUN] = WEAPON_MODE_DRAGONBREATH;  
      
    // 设置弹药  
    CCharacter *pChr = GameServer()->m_apPlayers[ClientId]->GetCharacter();  
    if(pChr)  
    {  
        pChr->SetWeaponAmmo(WEAPON_SHOTGUN, 10);  
    }  
      
    GameServer()->SendChatTarget(ClientId, "已切换到龙息弹模式！");  
}

void CGameControllerBausur::ProcessDragonBreathUpgrade(int ClientId)  
{  
    if(!GameServer()->m_apPlayers[ClientId])  
        return;  
      
    int CurrentLevel = m_aPlayerBranchLevels[ClientId][WEAPON_SHOTGUN][WEAPON_MODE_DRAGONBREATH];  
      
    if(CurrentLevel >= 3)  
    {  
        GameServer()->SendChatTarget(ClientId, "龙息弹已达到最高等级！");  
        return;  
    }  
      
    if(CurrentLevel == 0)  
    {  
        GameServer()->SendChatTarget(ClientId, "请先解锁龙息弹分支！");  
        return;  
    }  
      
    int Price = GetDragonBreathUpgradePrice(CurrentLevel);  
    if(GetCoins(ClientId) < Price)  
    {  
        char aBuf[128];  
        str_format(aBuf, sizeof(aBuf), "金币不足！需要 %d 金币", Price);  
        GameServer()->SendChatTarget(ClientId, aBuf);  
        return;  
    }  
      
    // 扣除金币并升级  
    AddCoins(ClientId, -Price);  
    m_aPlayerBranchLevels[ClientId][WEAPON_SHOTGUN][WEAPON_MODE_DRAGONBREATH]++;  
      
    char aBuf[128];  
    str_format(aBuf, sizeof(aBuf), "龙息弹升级成功！当前等级：𝕃𝕧%s",   
        GetLevelSymbol(m_aPlayerBranchLevels[ClientId][WEAPON_SHOTGUN][WEAPON_MODE_DRAGONBREATH]));  
    GameServer()->SendChatTarget(ClientId, aBuf);  
}

void CGameControllerBausur::SwitchToShotgunNormalMode(int ClientId)  
{  
    if(!GameServer()->m_apPlayers[ClientId])  
        return;  
          
    // 切换回普通霰弹枪模式  
    m_aPlayerWeaponModes[ClientId][WEAPON_SHOTGUN] = WEAPON_MODE_NORMAL;  
      
    // 设置弹药  
    CCharacter *pChr = GameServer()->m_apPlayers[ClientId]->GetCharacter();  
    if(pChr)  
    {  
        pChr->SetWeaponAmmo(WEAPON_SHOTGUN, 10);  
    }  
      
    GameServer()->SendChatTarget(ClientId, "已切换回霰弹枪普通模式！");  
}

void CGameControllerBausur::CreateBurnEffect(vec2 Pos)  
{  
    // 使用死亡飞溅粒子作为主要燃烧效果  
    GameServer()->CreateDeath(Pos, -1);  
      
    // 可以添加一些随机位置的死亡粒子增强效果  
    for(int i = 0; i < 2; i++)  
    {  
        vec2 EffectPos = Pos + vec2(  
            (rand() % 24) - 12,  // 小范围随机偏移  
            (rand() % 24) - 12  
        );  
        GameServer()->CreateDeath(EffectPos, -1);  
    }  
      
    // 偶尔添加燃烧声音  
    if(rand() % 6 == 0)  
    {  
        GameServer()->CreateSound(Pos, SOUND_PLAYER_PAIN_SHORT);  
    }  
}
 
void CGameControllerBausur::DestroyPlayerFreezeTraps(int ClientId)
{
	// 遍历并标记该玩家的所有冰冻陷阱为销毁
	for(auto pTrap : m_vpPlayerFreezeTraps[ClientId])
	{
		if(pTrap && !pTrap->IsMarkedForDestroy()) // 使用公共方法
		{
			pTrap->Reset(); // 标记为销毁
		}
	}
	m_vpPlayerFreezeTraps[ClientId].clear();
}

void CGameControllerBausur::CreateFreezeTrap(int ClientId)  
{  
    CPlayer *pPlayer = GameServer()->m_apPlayers[ClientId];  
    if(!pPlayer)  
        return;  
          
    CCharacter *pChr = pPlayer->GetCharacter();  
    if(!pChr)  
        return;  
          
    // 从角色位置向下检测地面  
    vec2 StartPos = pChr->m_Pos;  
    vec2 EndPos = vec2(StartPos.x, StartPos.y + 200); // 向下检测200像素  
    vec2 GroundPos;  
      
    // 使用碰撞检测找到地面  
    if(GameServer()->Collision()->IntersectLine(StartPos, EndPos, &GroundPos, nullptr))  
    {  
        // 在地面上方放置陷阱（避免卡进地里）  
        vec2 TrapPos = vec2(GroundPos.x, GroundPos.y - 16);  
          
        // 创建新的冰冻陷阱  
        CFreezeTrap *pTrap = new CFreezeTrap(&GameServer()->m_World, TrapPos, ClientId);  
        m_vpPlayerFreezeTraps[ClientId].push_back(pTrap);  
    }  
    else  
    {  
        // 如果没找到地面，使用默认位置  
        vec2 TrapPos = vec2(pChr->m_Pos.x, pChr->m_Pos.y + 32);  
        CFreezeTrap *pTrap = new CFreezeTrap(&GameServer()->m_World, TrapPos, ClientId);  
        m_vpPlayerFreezeTraps[ClientId].push_back(pTrap);  
    }  
}

void CGameControllerBausur::OnTurretPlaced(int ClientId, CTurret* pTurret)  
{  
    if(ClientId < 0 || ClientId >= MAX_CLIENTS || !pTurret)  
        return;  
          
    m_vpPlayerTurrets[ClientId].push_back(pTurret);  
      
    char aBuf[128];  
    str_format(aBuf, sizeof(aBuf), "炮台放置成功！当前数量: %d/%d",   
        (int)m_vpPlayerTurrets[ClientId].size(), MAX_TURRETS_PER_PLAYER);  
    GameServer()->SendChatTarget(ClientId, aBuf);  
}  
  
void CGameControllerBausur::OnTurretDestroyed(int ClientId, CTurret* pTurret)  
{  
    // 不立即删除，只发送消息  
    // 实际删除将在批量清理时进行  
    GameServer()->SendChatTarget(ClientId, "你的炮台被摧毁了！");  
}  
  
void CGameControllerBausur::CleanupDestroyedTurrets(int ClientId)  
{  
    if(ClientId < 0 || ClientId >= MAX_CLIENTS)  
        return;  
          
    // 使用 erase-remove 惯用法进行批量清理  
    m_vpPlayerTurrets[ClientId].erase(  
        std::remove_if(m_vpPlayerTurrets[ClientId].begin(),   
                      m_vpPlayerTurrets[ClientId].end(),  
                      [](CTurret* pTurret) {  
                          return !pTurret || pTurret->IsMarkedForDestroy();
                      }),  
        m_vpPlayerTurrets[ClientId].end()  
    );  
      
    // 重新计算准确的数量  
    m_aPlayerTurretCount[ClientId] = (int)m_vpPlayerTurrets[ClientId].size();  
}  
  
bool CGameControllerBausur::CanPlayerPlaceTurret(int ClientId)  
{  
    if(ClientId < 0 || ClientId >= MAX_CLIENTS)  
        return false;  
          
    // 只在需要时清理，而不是定期清理  
    CleanupDestroyedTurrets(ClientId);  
      
    return m_vpPlayerTurrets[ClientId].size() < MAX_TURRETS_PER_PLAYER;  
}  
  
void CGameControllerBausur::CreateTurretPreview(int ClientId)    
{    
    CPlayer *pPlayer = GameServer()->m_apPlayers[ClientId];    
    if(!pPlayer || !pPlayer->GetCharacter())    
        return;    
            
    // 检查是否可以放置炮台    
    if(!CanPlayerPlaceTurret(ClientId))    
    {    
        char aBuf[128];    
        str_format(aBuf, sizeof(aBuf), "炮台数量已达上限！当前: %d/%d",     
            (int)m_vpPlayerTurrets[ClientId].size(), MAX_TURRETS_PER_PLAYER);    
        GameServer()->SendChatTarget(ClientId, aBuf);    
        return;    
    }    
      
    // 清理玩家现有的预览实体  
    ClearPlayerPreviewEntities(ClientId);  
        
    // 创建新的炮台预览实体    
    vec2 PlayerPos = pPlayer->GetCharacter()->GetPos();    
    CTurret *pTurret = new CTurret(&GameServer()->m_World, PlayerPos, ClientId);  
      
    // 添加到预览实体列表  
    m_vpPlayerPreviewEntities[ClientId].push_back(pTurret);  
}

void CGameControllerBausur::ClearPlayerPreviewEntities(int ClientId)  
{  
    if(ClientId < 0 || ClientId >= MAX_CLIENTS)  
        return;  
          
    // 销毁所有预览状态的实体  
    for(auto it = m_vpPlayerPreviewEntities[ClientId].begin();   
        it != m_vpPlayerPreviewEntities[ClientId].end();)  
    {  
        CPreviewableEntity *pEntity = *it;  
        if(pEntity && pEntity->IsPreview())  
        {  
            pEntity->CancelPreview(); // 标记为销毁，GameWorld会处理实际删除  
            it = m_vpPlayerPreviewEntities[ClientId].erase(it);  
        }  
        else  
        {  
            ++it;  
        }  
    }  
}
  
void CGameControllerBausur::OnPreviewEntityDestroyed(int ClientId, CPreviewableEntity *pEntity)  
{  
    if(ClientId < 0 || ClientId >= MAX_CLIENTS)  
        return;  
          
    // 从预览实体列表中移除  
    auto &playerEntities = m_vpPlayerPreviewEntities[ClientId];  
    playerEntities.erase(  
        std::remove(playerEntities.begin(), playerEntities.end(), pEntity),  
        playerEntities.end()  
    );  
}
  

  




