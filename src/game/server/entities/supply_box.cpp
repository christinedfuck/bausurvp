#include "supply_box.h"  
#include <game/server/gamecontext.h>  
#include <game/server/player.h>  
#include <game/generated/protocol.h>  
#include <game/server/entities/ddnet_pvp/vanilla_pickup.h>  
#include <game/server/entities/moneybag.h>  
#include "character.h"
#include <algorithm>

  
CSupplyBox::CSupplyBox(CGameWorld *pGameWorld, vec2 Pos, int BoxSize) :  
    CEntity(pGameWorld, CGameWorld::ENTTYPE_LASER, Pos, 32.0f),  
    m_IsOpened(false),  
    m_BoxSize(BoxSize),  
    m_LatchProgress(0.0f),  
    m_LastPlayerCheckTick(0),  
    m_PlayerNearby(false)  
{  

    for(int i = 0; i < 5; i++)  
        m_LaserIDs[i] = Server()->SnapNewId();  
      
    CreateLasers();  
    GameWorld()->InsertEntity(this);  
}  
  
CSupplyBox::~CSupplyBox()  
{  
    DestroyLasers();  
      
 
    for(int i = 0; i < 5; i++)  
        Server()->SnapFreeId(m_LaserIDs[i]);  
}  
  
void CSupplyBox::Reset()  
{  
    m_MarkedForDestroy = true;  
}  
  
void CSupplyBox::Tick()  
{  
    if(m_MarkedForDestroy || m_IsOpened)  
        return;  
      

    if(Server()->Tick() - m_LastPlayerCheckTick >= 10)  
    {  
        CheckPlayerProximity();  
        m_LastPlayerCheckTick = Server()->Tick();  
    }  

    if(m_PlayerNearby && m_LatchProgress < 1.0f)  
    {  
        m_LatchProgress += 0.02f;    
        if(m_LatchProgress >= 1.0f)  
        {  
            m_LatchProgress = 1.0f;  
            OpenBox();  
        }  
        UpdateLatchPosition();  
    }  
    else if(!m_PlayerNearby && m_LatchProgress > 0.0f)  
    {  

        m_LatchProgress -= 0.01f;  
        if(m_LatchProgress < 0.0f)  
            m_LatchProgress = 0.0f;  
        UpdateLatchPosition();  
    }  
}  
  
void CSupplyBox::Snap(int SnappingClient)  
{  
    if(NetworkClipped(SnappingClient) || m_MarkedForDestroy || m_IsOpened)  
        return;  
      

    float BoxWidth = 2 * 32.0f;  // 固定2格宽  
    float BoxHeight = 1 * 32.0f; // 固定1格高  
    int SnappingClientVersion = GameServer()->GetClientVersion(SnappingClient);  
      

    GameServer()->SnapLaserObject(CSnapContext(SnappingClientVersion), m_LaserIDs[0],  
        vec2(m_Pos.x - BoxWidth/2, m_Pos.y - BoxHeight/2),   
        vec2(m_Pos.x + BoxWidth/2, m_Pos.y - BoxHeight/2),   
        Server()->Tick(), -1, LASERTYPE_DOOR, 0, 0);  
      
    // 下边框  
    GameServer()->SnapLaserObject(CSnapContext(SnappingClientVersion), m_LaserIDs[1],  
        vec2(m_Pos.x - BoxWidth/2, m_Pos.y + BoxHeight/2),   
        vec2(m_Pos.x + BoxWidth/2, m_Pos.y + BoxHeight/2),   
        Server()->Tick(), -1, LASERTYPE_DOOR, 0, 0);  
      
    // 左边框
    GameServer()->SnapLaserObject(CSnapContext(SnappingClientVersion), m_LaserIDs[2],  
        vec2(m_Pos.x - BoxWidth/2, m_Pos.y - BoxHeight/2),   
        vec2(m_Pos.x - BoxWidth/2, m_Pos.y + BoxHeight/2),   
        Server()->Tick(), -1, LASERTYPE_DOOR, 0, 0);  
      
    // 右边框  
    GameServer()->SnapLaserObject(CSnapContext(SnappingClientVersion), m_LaserIDs[3],  
        vec2(m_Pos.x + BoxWidth/2, m_Pos.y - BoxHeight/2),   
        vec2(m_Pos.x + BoxWidth/2, m_Pos.y + BoxHeight/2),   
        Server()->Tick(), -1, LASERTYPE_DOOR, 0, 0);  
      
    // 栓扣激光（最后渲染，确保在边框上方显示）  
    float LatchX = m_Pos.x - BoxWidth/2 + (BoxWidth * m_LatchProgress);  
    GameServer()->SnapLaserObject(CSnapContext(SnappingClientVersion), m_LaserIDs[4],  
        vec2(LatchX, m_Pos.y),   
        vec2(LatchX, m_Pos.y),   
        Server()->Tick() + 3, -1, LASERTYPE_FREEZE, 0, 0); 
}
  
void CSupplyBox::CheckPlayerProximity()  
{  
    m_PlayerNearby = false;  
      
    for(int i = 0; i < MAX_CLIENTS; i++)  
    {  
        CPlayer *pPlayer = GameServer()->m_apPlayers[i];  
        if(!pPlayer)  
            continue;  
              
        CCharacter *pChr = pPlayer->GetCharacter();  
        if(!pChr || !pChr->IsAlive())  
            continue;  
          

        CGameControllerBausur *pController = (CGameControllerBausur*)GameServer()->m_pController;  
        if(pController && (pController->IsZombieBot(i) || pController->IsInfected(i)))  
            continue;  
          
        float Distance = distance(m_Pos, pChr->GetPos());  
        if(Distance < 64.0f)  
        {  
            m_PlayerNearby = true;  
            break;  
        }  
    }  
}
  
void CSupplyBox::OpenBox()  
{  
    if(m_IsOpened)  
        return;  
      
    m_IsOpened = true;  
      
  
    GameServer()->CreateSound(m_Pos, SOUND_PICKUP_ARMOR);  
      

    SpawnReward();  
      

    m_MarkedForDestroy = true;  
}  
  
void CSupplyBox::CreateLasers()  
{  

}  
  
void CSupplyBox::UpdateLatchPosition()  
{  

}  
  
void CSupplyBox::SpawnReward()  
{  

    enum RewardType {  
        REWARD_MONEY_BAG = 0,  
        REWARD_GRENADE,  
        REWARD_SHOTGUN,   
        REWARD_LASER,  
        REWARD_NINJA,  
        REWARD_HEALTH,  
        REWARD_ARMOR,  
        REWARD_COUNT  
    };  
      

    std::vector<int> AvailableRewards;  
    for(int i = 0; i < REWARD_COUNT; i++)  
    {  
        AvailableRewards.push_back(i);  
    }  
      

    for(int i = AvailableRewards.size() - 1; i > 0; i--)  
    {  
        int j = rand() % (i + 1);  
        std::swap(AvailableRewards[i], AvailableRewards[j]);  
    }  
      

    int RewardsToSpawn = std::min(3, (int)AvailableRewards.size());  
      

    int LifeTime = 30 * Server()->TickSpeed();  
      
    for(int i = 0; i < RewardsToSpawn; i++)  
    {  
        // 生成随机弹射角度和速度  
        float Angle = -pi/2 + (rand() % 60 - 30) * pi/180.0f; // -60度到+60度范围内的向上角度  
        float Speed = 8.0f + (rand() % 8); // 8-15的随机速度  
        vec2 LaunchVelocity = vec2(cos(Angle) * Speed, sin(Angle) * Speed);  
          
        // 计算每个奖励的偏移位置，避免重叠  
        vec2 SpawnPos = m_Pos + vec2((i - 1) * 10.0f, 0);  
          
        switch(AvailableRewards[i])  
        {  
            case REWARD_MONEY_BAG:  
            {  
                // 生成20-60金币的钱袋，带弹射速度  
                int CoinAmount = 20 + (rand() % 41); // 20-60金币  
                new CMoneyBag(&GameServer()->m_World, SpawnPos, CoinAmount, -1, LaunchVelocity);  
                break;  
            }  
            case REWARD_GRENADE:  
            {  
                // 生成榴弹炮pickup，带弹射速度和生命周期  
                CVanillaPickup *pPickup = new CVanillaPickup(&GameServer()->m_World, POWERUP_WEAPON, WEAPON_GRENADE, 0, 0, LaunchVelocity, LifeTime);  
                pPickup->m_Pos = SpawnPos;  
                break;  
            }  
            case REWARD_SHOTGUN:  
            {  
                // 生成霰弹枪pickup，带弹射速度和生命周期  
                CVanillaPickup *pPickup = new CVanillaPickup(&GameServer()->m_World, POWERUP_WEAPON, WEAPON_SHOTGUN, 0, 0, LaunchVelocity, LifeTime);  
                pPickup->m_Pos = SpawnPos;  
                break;  
            }  
            case REWARD_LASER:  
            {  
                // 生成激光枪pickup，带弹射速度和生命周期  
                CVanillaPickup *pPickup = new CVanillaPickup(&GameServer()->m_World, POWERUP_WEAPON, WEAPON_LASER, 0, 0, LaunchVelocity, LifeTime);  
                pPickup->m_Pos = SpawnPos;  
                break;  
            }  
            case REWARD_NINJA:  
            {  
                // 生成武士刀pickup，带弹射速度和生命周期  
                CVanillaPickup *pPickup = new CVanillaPickup(&GameServer()->m_World, POWERUP_NINJA, WEAPON_NINJA, 0, 0, LaunchVelocity, LifeTime);  
                pPickup->m_Pos = SpawnPos;  
                break;  
            }  
            case REWARD_HEALTH:  
            {  
                // 生成血包pickup，带弹射速度和生命周期  
                CVanillaPickup *pPickup = new CVanillaPickup(&GameServer()->m_World, POWERUP_HEALTH, 0, 0, 0, LaunchVelocity, LifeTime);  
                pPickup->m_Pos = SpawnPos;  
                break;  
            }  
            case REWARD_ARMOR:  
            {  
                // 生成护盾pickup，带弹射速度和生命周期  
                CVanillaPickup *pPickup = new CVanillaPickup(&GameServer()->m_World, POWERUP_ARMOR, 0, 0, 0, LaunchVelocity, LifeTime);  
                pPickup->m_Pos = SpawnPos;  
                break;  
            }  
        }  
    }  
      

    GameServer()->CreateSound(m_Pos, SOUND_PICKUP_HEALTH);  
}

  
void CSupplyBox::DestroyLasers()  
{  

}