#include "moneybag.h"  
#include "character.h"  
#include <algorithm>
  
#include <game/generated/protocol.h>  
#include <game/server/gamecontext.h>  
#include <game/server/player.h>  
#include <game/server/gamemodes/bausur/bausur.h>  
  
static constexpr int gs_MoneyBagPhysSize = 14;  
  
CMoneyBag::CMoneyBag(CGameWorld *pGameWorld, vec2 Pos, int CoinAmount, int KillerId, vec2 VictimVel) :  
    CEntity(pGameWorld, CGameWorld::ENTTYPE_PICKUP, Pos, gs_MoneyBagPhysSize)  
{  
    m_CoinAmount = CoinAmount;  
    m_KillerId = KillerId;  
    m_SpawnTick = Server()->Tick();  
    m_AutoFlyTick = m_SpawnTick + Server()->TickSpeed() * 3;  
    m_Picked = false;  
      

    m_IsGrounded = false;  
    m_BounceCount = 0;  
    m_Friction = 0.75f;  
    m_Elasticity = 0.6f; 
    m_FlyingToKiller = false;  
    m_InitialAmount = 1.0f;   
      

    if(KillerId >= 0)  
    {  

        if(length(VictimVel) > 0.1f) 
        {  
            m_Vel = VictimVel * 0.8f; 
        }  
        else  
        {  

            float HorizontalForce = (rand() % 10 + 5) * (rand() % 2 == 0 ? 1.0f : -1.0f); 
            float VerticalForce = -(rand() % 5 + 8); 
            m_Vel = vec2(HorizontalForce, VerticalForce); 
        }  
    }  
    else  
    {  
        m_Vel = vec2(0, 0);
    }  
      
    GameWorld()->InsertEntity(this);  
}
void CMoneyBag::Reset()  
{  
    m_MarkedForDestroy = true;  
}  
  
void CMoneyBag::Tick()  
{  

    if(m_KillerId >= 0 && Server()->Tick() >= m_AutoFlyTick && !m_Picked && !m_FlyingToKiller)  
    {  
        m_FlyingToKiller = true;  
    }  
      
 
    if(m_FlyingToKiller)  
    {  
        CPlayer *pKiller = GameServer()->m_apPlayers[m_KillerId];  
        if(!pKiller || !pKiller->GetCharacter() || !pKiller->GetCharacter()->IsAlive())  
        {  
            m_MarkedForDestroy = true;  
            return;  
        }  
          
        vec2 KillerPos = pKiller->GetCharacter()->GetPos();  
        float Distance = distance(m_Pos, KillerPos);  
          

        if(Distance < GetProximityRadius())  
        {  
            CGameControllerBausur *pController =   
                static_cast<CGameControllerBausur*>(GameServer()->m_pController);  
              
            if(pController)  
            {  
                pController->AddCoins(m_KillerId, m_CoinAmount);  
                  

            }  
              
            m_MarkedForDestroy = true;  
            return;  
        }  
          

        vec2 Dir = normalize(KillerPos - m_Pos);  
        float FlySpeed = std::clamp(Distance, 0.0f, 16.0f); 
          
   
        m_Pos += Dir * FlySpeed * (1.0f - m_InitialAmount) + m_Vel * m_InitialAmount;  
        m_InitialAmount *= 0.98f; 
          
        return;  
    }  
    if(!m_IsGrounded)  
    {  
        m_Vel.y += GameWorld()->m_Core.m_aTuning[0].m_Gravity;  
    }  

    if(m_IsGrounded)  
    {  
        m_Vel.x *= m_Friction; // 地面摩擦  
    }  
    else  
    {  
        m_Vel.x *= 0.98f; // 空气阻力  
    }  
      
    // 移动并检测碰撞  
    vec2 NewPos = m_Pos + m_Vel;  
      
    // 地面碰撞检测  
    if(GameServer()->Collision()->CheckPoint(NewPos.x, NewPos.y + GetProximityRadius()))  
    {  
        if(m_Vel.y > 0) 
        {  
            m_Vel.y *= -m_Elasticity; 
            m_BounceCount++;  
              

            if(m_BounceCount > 3 || abs(m_Vel.y) < 1.0f)  
            {  
                m_Vel.y = 0;  
                m_IsGrounded = true;  
            }  
        }  
    }  
    else  
    {  
        m_IsGrounded = false;  
        m_Pos = NewPos;  
    }  
 
    if(m_KillerId >= 0 && Server()->Tick() >= m_AutoFlyTick && !m_Picked)  
    {  
        FlyToKiller();  
        return;  
    }  
      

    CEntity *apEnts[MAX_CLIENTS];  
    int Num = GameWorld()->FindEntities(m_Pos, GetProximityRadius() + ms_CollisionExtraSize,   
                                       apEnts, MAX_CLIENTS, CGameWorld::ENTTYPE_CHARACTER);  
      
    for(int i = 0; i < Num; ++i)  
    {  
        auto *pChr = static_cast<CCharacter *>(apEnts[i]);  
        if(pChr && pChr->IsAlive() && !m_Picked)  
        {  
            int ClientId = pChr->GetPlayer()->GetCid();  
              
            // 获取游戏控制器  
            CGameControllerBausur *pController =   
                static_cast<CGameControllerBausur*>(GameServer()->m_pController);  
              
            if(pController)  
            {  
     
                if(!pController->IsHuman(ClientId))  
                {  
                    continue;  
                }  
                  
     
                pController->AddCoins(ClientId, m_CoinAmount);  
                  

                GameServer()->CreateSound(m_Pos, SOUND_PICKUP_HEALTH, pChr->TeamMask());  

                  
                m_Picked = true;  
                m_MarkedForDestroy = true;  
                return;  
            }  
        }  
    } 
}  
  
void CMoneyBag::TickPaused()  
{  
    
}  
  
void CMoneyBag::Snap(int SnappingClient)  
{  
    if(NetworkClipped(SnappingClient) || m_Picked)  
        return;  
      
 
    CNetObj_Projectile *pMainProj = static_cast<CNetObj_Projectile *>(Server()->SnapNewItem(NETOBJTYPE_PROJECTILE, GetId(), sizeof(CNetObj_Projectile)));  
    if(pMainProj)  
    {  
        pMainProj->m_X = (int)m_Pos.x;  
        pMainProj->m_Y = (int)m_Pos.y;  
        pMainProj->m_VelX = 0;  
        pMainProj->m_VelY = 0;  
        pMainProj->m_StartTick = Server()->Tick();  
        pMainProj->m_Type = WEAPON_LASER;  
    }  
    if(Server()->Tick() % 2 != 0) 
        return;
      
 
    const int NumBullets = 1; 
    const float Radius = 30.0f; 
    float RotationSpeed = 2.0f * pi / (0.5 * Server()->TickSpeed()); 
    float CurrentRotation = (Server()->Tick() * RotationSpeed);  
      
    for(int i = 0; i < NumBullets; i++)  
    {  
        float Angle = CurrentRotation + (i * 2.0f * pi / NumBullets);  
        vec2 BulletPos = m_Pos + vec2(cos(Angle) * Radius, sin(Angle) * Radius);  
          

        int BulletId = GetId() + 1000 + i;  
          
        CNetObj_Projectile *pBullet = static_cast<CNetObj_Projectile *>(Server()->SnapNewItem(NETOBJTYPE_PROJECTILE, BulletId, sizeof(CNetObj_Projectile)));  
        if(pBullet)  
        {  
            pBullet->m_X = (int)BulletPos.x;  
            pBullet->m_Y = (int)BulletPos.y;  
            pBullet->m_VelX = 0;  
            pBullet->m_VelY = 0;  
            pBullet->m_StartTick = Server()->Tick();  
            pBullet->m_Type = WEAPON_GUN;  
        }  
    }  
}
  
void CMoneyBag::FlyToKiller()  
{  
    if(m_KillerId < 0 || m_KillerId >= MAX_CLIENTS)  
    {  
        m_MarkedForDestroy = true;  
        return;  
    }  
      
    CPlayer *pKiller = GameServer()->m_apPlayers[m_KillerId];  
    if(!pKiller || !pKiller->GetCharacter() || !pKiller->GetCharacter()->IsAlive())  
    {  
        m_MarkedForDestroy = true;  
        return;  
    }  
      

    CGameControllerBausur *pController =   
        static_cast<CGameControllerBausur*>(GameServer()->m_pController);  
      
    if(pController)  
    {  
        pController->AddCoins(m_KillerId, m_CoinAmount);  
          
        char aBuf[128];  
        str_format(aBuf, sizeof(aBuf), "获得 %d 金币！", m_CoinAmount);  
        GameServer()->SendChatTarget(m_KillerId, aBuf);  
    }  
      
    m_MarkedForDestroy = true;  
}
