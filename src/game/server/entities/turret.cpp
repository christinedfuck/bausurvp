#include "turret.h"  
#include "character.h"
#include <game/server/gamecontext.h>  
#include <game/server/player.h>  
#include <game/server/gamemodes/bausur/bausur.h>  
#include <game/server/entities/projectile.h>  
  
CTurret::CTurret(CGameWorld *pGameWorld, vec2 Pos, int OwnerId) :  
    CPreviewableEntity(pGameWorld, CGameWorld::ENTTYPE_PICKUP, Pos, OwnerId, vec2(64, 64)),  
    m_AttackRange(400),  
    m_AttackCooldown(Server()->TickSpeed() * 2), // 2秒冷却  
    m_LastAttackTick(0),  
    m_Health(200),  
    m_MaxHealth(200)  ,
    m_HasBeenPlaced(false) 
{  

    SetPreviewColor(0x00FF00);  
    for(int i = 0; i < 8; i++)  
    m_BaseLaserIds[i] = Server()->SnapNewId();  
    m_BarrelLaserId = Server()->SnapNewId();  
    m_SupportLaserIds[0] = Server()->SnapNewId();  
    m_SupportLaserIds[1] = Server()->SnapNewId();  
    m_AimLaserId = Server()->SnapNewId();  
    m_pCurrentTarget = nullptr;  
    m_LastDamageTick = 0;  
    m_DamageInterval = Server()->TickSpeed(); // 1秒间隔  
    m_DamagePerSecond = 5; // 每秒5点伤害
    m_HeartLaserId = Server()->SnapNewId();
}  

CTurret::~CTurret()  
{  

    for(int i = 0; i < 8; i++)  
        Server()->SnapFreeId(m_BaseLaserIds[i]);  
      

    Server()->SnapFreeId(m_BarrelLaserId);  
    Server()->SnapFreeId(m_SupportLaserIds[0]);  
    Server()->SnapFreeId(m_SupportLaserIds[1]);  
    Server()->SnapFreeId(m_AimLaserId);  
    Server()->SnapFreeId(m_HeartLaserId);
}
  
void CTurret::OnPlaced()    
{    

    if(!m_HasBeenPlaced)  
    {  
        CGameControllerBausur *pController = (CGameControllerBausur*)GameServer()->m_pController;    
        if(pController)    
        {    
            pController->OnTurretPlaced(m_OwnerId, this);    
        }  
        m_HasBeenPlaced = true;  
    }  
} 
  
void CTurret::OnPreviewDestroy()  
{  

}  
  
CCharacter* CTurret::FindNearestZombie()  
{  
    if(m_State != STATE_PLACED)  
        return nullptr;  
          
    CGameControllerBausur *pController = (CGameControllerBausur*)GameServer()->m_pController;  
    if(!pController)  
        return nullptr;  
      

    CEntity *apEntities[MAX_CLIENTS];  
    int NumEntities = GameWorld()->FindEntities(m_Pos, m_AttackRange,   
        apEntities, MAX_CLIENTS, CGameWorld::ENTTYPE_CHARACTER);  
      
    CCharacter *pClosestZombie = nullptr;  
    float ClosestDistance = m_AttackRange;  
      
    for(int i = 0; i < NumEntities; i++)  
    {  
        CCharacter *pChar = static_cast<CCharacter *>(apEntities[i]);  
        if(!pChar || !pChar->IsAlive())  
            continue;  
              
        int ClientId = pChar->GetPlayer()->GetCid();  
          

        if(pController->IsZombieBot(ClientId) || pController->IsInfected(ClientId))  
        {  
            float Distance = distance(m_Pos, pChar->GetPos());  
              

            if(!Collision()->IntersectLine(m_Pos, pChar->GetPos(), nullptr, nullptr))  
            {  
                if(Distance < ClosestDistance)  
                {  
                    ClosestDistance = Distance;  
                    pClosestZombie = pChar;  
                }  
            }  
        }  
    } 
    if(m_pCurrentTarget && m_pCurrentTarget->IsAlive())  
    {  
        float Distance = distance(m_Pos, m_pCurrentTarget->GetPos());  
        if(Distance <= m_AttackRange &&   
        !Collision()->IntersectLine(m_Pos, m_pCurrentTarget->GetPos(), nullptr, nullptr))  
        {  
            return m_pCurrentTarget;
        }  
    } 
      
    return pClosestZombie;  
}  
  
void CTurret::AttackNearbyZombies()  
{  
 
    CCharacter *pTarget = FindNearestZombie();  
      

    m_pCurrentTarget = pTarget;  
      

    if(m_pCurrentTarget && Server()->Tick() - m_LastDamageTick >= m_DamageInterval)  
    {  

        m_pCurrentTarget->TakeDamage(vec2(0, 0), m_DamagePerSecond, m_OwnerId, WEAPON_LASER);  
          

        GameServer()->CreateSound(m_Pos, SOUND_LASER_FIRE);  
          

        m_LastDamageTick = Server()->Tick();  
    }  
} 
  
void CTurret::Tick()  
{  
    CPreviewableEntity::Tick();  
      
    if(m_State == STATE_PLACED)  
    {  
        if(IsDestroyed())  
        {  

            m_MarkedForDestroy = true;  
              

            CGameControllerBausur *pController = (CGameControllerBausur*)GameServer()->m_pController;  
            if(pController)  
            {  
                pController->OnTurretDestroyed(m_OwnerId, this);  
            }  
              

            GameServer()->CreateExplosion(m_Pos, m_OwnerId, WEAPON_GRENADE, false, 0, -1);  
            return;  
        }  
          

        AttackNearbyZombies();  
    }  
}
  
void CTurret::Snap(int SnappingClient)    
{    
    CPreviewableEntity::Snap(SnappingClient); 
    if(m_State == STATE_PREVIEW)  
    {  

        return;  
    }  
    else if(m_State == STATE_PLACED)    
    {    
        if(NetworkClipped(SnappingClient))    
            return;    
          
        int SnappingClientVersion = GameServer()->GetClientVersion(SnappingClient);  
          
        // 绘制炮台底座（八边形）  
        const int NumSides = 8;  
        const float BaseRadius = 32.0f;  
          
        for(int i = 0; i < NumSides; i++)  
        {  
            float Angle1 = (i * 2.0f * pi) / NumSides;  
            float Angle2 = ((i + 1) * 2.0f * pi) / NumSides;  
              
            vec2 Point1 = m_Pos + vec2(cos(Angle1), sin(Angle1)) * BaseRadius;  
            vec2 Point2 = m_Pos + vec2(cos(Angle2), sin(Angle2)) * BaseRadius;  
              
            GameServer()->SnapLaserObject(  
                CSnapContext(SnappingClientVersion),  
                m_BaseLaserIds[i],  
                Point1, Point2,  
                Server()->Tick(), -1,  
                LASERTYPE_DOOR, 0, 0  
            );  
        }  
          
        // 绘制炮管（指向最近的僵尸）  
        CCharacter *pTarget = FindNearestZombie();  
        vec2 BarrelDirection = vec2(1, 0); // 默认向右  
        if(pTarget)  
        {  
            BarrelDirection = normalize(pTarget->GetPos() - m_Pos);  
        }  
          
        vec2 BarrelEnd = m_Pos + BarrelDirection * 48.0f;  
        GameServer()->SnapLaserObject(  
            CSnapContext(SnappingClientVersion),  
            m_BarrelLaserId,  
            m_Pos, BarrelEnd,  
            Server()->Tick(), -1,  
            LASERTYPE_RIFLE, 0, 0  
        );  
          
        // 绘制炮管支架（十字形）  
        float SupportSize = 16.0f;  
        GameServer()->SnapLaserObject(  
            CSnapContext(SnappingClientVersion),  
            m_SupportLaserIds[0],  
            vec2(m_Pos.x - SupportSize, m_Pos.y),  
            vec2(m_Pos.x + SupportSize, m_Pos.y),  
            Server()->Tick(), -1,  
            LASERTYPE_DOOR, 0, 0  
        );  
          
        GameServer()->SnapLaserObject(  
            CSnapContext(SnappingClientVersion),  
            m_SupportLaserIds[1],  
            vec2(m_Pos.x, m_Pos.y - SupportSize),  
            vec2(m_Pos.x, m_Pos.y + SupportSize),  
            Server()->Tick(), -1,  
            LASERTYPE_DOOR, 0, 0  
        );  
          

        if(pTarget)  
        {  
            GameServer()->SnapLaserObject(  
                CSnapContext(SnappingClientVersion),  
                m_AimLaserId,  
                BarrelEnd,  
                pTarget->GetPos(),  
                Server()->Tick(), -1,  
                LASERTYPE_FREEZE, 0, 0xFF0000
            );  
        }  
    }    
    if(SnappingClient == m_OwnerId)  
    {  

        CNetObj_Pickup *pPickup = static_cast<CNetObj_Pickup *>(Server()->SnapNewItem(NETOBJTYPE_PICKUP, GetId() + 1000, sizeof(CNetObj_Pickup)));  
        if(pPickup)  
        {  
            vec2 HeartPos = vec2(m_Pos.x, m_Pos.y - 40); // 炮台上方40像素  
            pPickup->m_X = (int)HeartPos.x;  
            pPickup->m_Y = (int)HeartPos.y;  
            pPickup->m_Type = POWERUP_HEALTH;
            pPickup->m_Subtype = 0;  
        }  
    }
}
  
void CTurret::TakeDamage(int Damage)  
{  
    if(m_State != STATE_PLACED)  
        return;  
          
    m_Health = maximum(0, m_Health - Damage);  
      
    // 播放受伤音效  
    GameServer()->CreateSound(m_Pos, SOUND_PLAYER_PAIN_SHORT);  
}

void CTurret::SaveCurrentState()
{  
    m_SavedState.m_Health = m_Health;  
    m_SavedState.m_MaxHealth = m_MaxHealth;  
    m_HasSavedState = true;  
}  
  
void CTurret::RestoreState() 
{  
    if(m_HasSavedState)  
    {  
        m_Health = m_SavedState.m_Health;  
        m_MaxHealth = m_SavedState.m_MaxHealth;  
    }  
}  
  
void CTurret::OnReEditStarted()  
{  
    SaveCurrentState();  

}