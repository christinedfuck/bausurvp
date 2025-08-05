#include "car.h"
#include <game/server/entities/character.h>
#include <game/server/gamecontext.h>
#include <game/server/player.h>
#include <game/gamecore.h>  

CCar::CCar(CGameWorld *pGameWorld, vec2 Pos, int Team) :
	CEntity(pGameWorld, CGameWorld::ENTTYPE_CAR, Pos)
{
	m_Health = 10;
	m_Team = Team;
	m_Owner = -1;
	m_Vel = vec2(0, 0);

	for(int i = 0; i < CAR_EXTRA_IDS; i++)
		m_IDs[i] = Server()->SnapNewId(); 

	GameWorld()->InsertEntity(this);
}

CCar::~CCar()
{
	for(int i = 0; i < CAR_EXTRA_IDS; i++)
		Server()->SnapFreeId(m_IDs[i]); 
}

void CCar::Tick()  
{  

    if(m_IsExploding)  
    {  
        m_ExplodeCountdown--;  
        if(m_ExplodeCountdown <= 0)  
        {  
            Explode(); // 倒计时结束，执行爆炸  
            return;  
        }  
    }
    if(m_ExitCooldown > 0)  
    {  
        m_ExitCooldown--;  
    }    
    if(m_Owner >= 0)    
    {    
        if(GameServer()->GetPlayerChar(m_Owner))    
        {    
            CCharacter *pChr = GameServer()->GetPlayerChar(m_Owner);    
              
      
            CGameControllerBausur *pController = (CGameControllerBausur*)GameServer()->m_pController;  
            if(pController->IsInfected(m_Owner))  
            {  
                ExitVehicle(pChr);  
                return;  
            }  
              
            if(pChr->m_LatestInput.m_Jump)    
            {    
                if(!m_JumpPressed) 
                {    
                    dbg_msg("car", "Jump detected, exiting vehicle");    
                    ExitVehicle(pChr);    
                    m_JumpPressed = true;    
                    return;    
                }    
            }    
            else    
            {    
                m_JumpPressed = false;    
            } 
            if(length(m_Vel) > 5.0f) 
            {  
                CheckZombieCollision();  
            }  
              
 
            SendHealthBroadcast();    

            pChr->SetVehiclePosition(vec2(m_Pos.x, m_Pos.y - 2.f));    
            pChr->SetVehicleHookState(HOOK_IDLE);    
            pChr->SetVehicleVelocity(m_Vel);    
                
            if(pChr->GetVehicleDirection() < 0)    
                m_Vel.x = SaturatedAdd(-(float)CAR_MAX_SPEED, (float)CAR_MAX_SPEED, m_Vel.x, -(float)CAR_ACCEL);    
            else if(pChr->GetVehicleDirection() > 0)    
                m_Vel.x = SaturatedAdd(-(float)CAR_MAX_SPEED, (float)CAR_MAX_SPEED, m_Vel.x, (float)CAR_ACCEL);    
            else    
                m_Vel.x *= 0.85f;   
            if(abs(m_Vel.x) > 1.0f) 
            {  
                CheckAndHandleSlope();  
            }   
    
            m_Vel.y += 0.5f;    
            vec2 NewPos = m_Pos;    
            VehicleMoveBox(&NewPos, &m_Vel, vec2(31.0f * 3, 16.0f), vec2(0, 0));  
            m_Pos = NewPos;    
    

        }  
        else  
            m_Owner = -1;  
    }  
    else  
    {  
        bool IsGrounded = false;  
        if(GameServer()->Collision()->CheckPoint(m_Pos.x + 31.0f * 3 / 2, m_Pos.y + 16.0f / 2 + 5))  
            IsGrounded = true;  
        if(GameServer()->Collision()->CheckPoint(m_Pos.x - 31.0f * 3 / 2, m_Pos.y + 16.0f / 2 + 5))  
            IsGrounded = true;  
  

        if(IsGrounded)  
        {  
            m_Vel.x *= 0.75f; // 地面摩擦  
        }  
        else  
        {  
            m_Vel.x *= 0.98f; // 空气阻力  
        }  
  

        m_Vel.y += GameWorld()->m_Core.m_aTuning[0].m_Gravity;  

        vec2 NewPos = m_Pos;  
        VehicleMoveBox(&NewPos, &m_Vel, vec2(31.0f * 3, 16.0f), vec2(0.5f, 0.5f));
        m_Pos = NewPos;  
        CCharacter *pChr = GameWorld()->ClosestCharacter(m_Pos, 32.f, NULL);    
        if(pChr && !pChr->m_OnVehicle)    
        {    
  
            if(m_ExitCooldown > 0 && pChr->GetPlayer()->GetCid() == m_LastExitedPlayer)    
            {    
                return; // 跳过自动上车    
            }    
              

            CGameControllerBausur *pController = (CGameControllerBausur*)GameServer()->m_pController;  
            if(pController->IsInfected(pChr->GetPlayer()->GetCid()))  
            {  
                return; // 感染者不能上车  
            }  
                
            pChr->m_OnVehicle = true;    
            m_Owner = pChr->GetPlayer()->GetCid();    
            m_Pos.y -= 16;    
        }    
    }  
}

void CCar::Snap(int SnappingClient)  
{  
    if(NetworkClipped(SnappingClient))  
        return;  
  

    bool ShouldRender = true;  
    if(m_IsExploding)  
    {  
        int ElapsedTicks = Server()->Tick() - m_ExplodeStartTick;  
        int TotalCountdownTicks = Server()->TickSpeed() * 3;  
          

        float Progress = (float)ElapsedTicks / TotalCountdownTicks;  
        int BlinkInterval = maximum(2, (int)(20 * (1.0f - Progress))); 
          
        ShouldRender = (Server()->Tick() / BlinkInterval) % 2 == 0;  
    }  
      
    if(!ShouldRender)  
        return; 
  

    {  
        CNetObj_Pickup *pP = static_cast<CNetObj_Pickup *>(Server()->SnapNewItem(NETOBJTYPE_PICKUP, GetId(), sizeof(CNetObj_Pickup)));  
        if(!pP) return;  
        pP->m_X = (int)m_Pos.x;  
        pP->m_Y = (int)m_Pos.y - 32.f;  
        pP->m_Type = POWERUP_ARMOR; 
        pP->m_Subtype = 0;  
    }  
  
    {  
        CNetObj_Pickup *pP = static_cast<CNetObj_Pickup *>(Server()->SnapNewItem(NETOBJTYPE_PICKUP, m_IDs[0], sizeof(CNetObj_Pickup)));  
        if(!pP) return;  
        pP->m_X = (int)m_Pos.x - 32.f;  
        pP->m_Y = (int)m_Pos.y;  
        pP->m_Type = POWERUP_HEALTH; 
        pP->m_Subtype = 0;  
    }  
  
    {  
        CNetObj_Pickup *pP = static_cast<CNetObj_Pickup *>(Server()->SnapNewItem(NETOBJTYPE_PICKUP, m_IDs[1], sizeof(CNetObj_Pickup)));  
        if(!pP) return;  
        pP->m_X = (int)m_Pos.x + 32.f;  
        pP->m_Y = (int)m_Pos.y;  
        pP->m_Type = POWERUP_HEALTH; 
        pP->m_Subtype = 0;  
    }  
}

void CCar::ExitVehicle(CCharacter *pChr)  
{  
    if(!pChr || m_Owner < 0)  
        return;  
          
    // 记录下车的玩家和设置冷却时间  
    m_LastExitedPlayer = m_Owner;  
    m_ExitCooldown = Server()->TickSpeed() * 2; 
      
    // 重置玩家载具状态  
    pChr->m_OnVehicle = false;  
      
  
    pChr->SetVehicleVelocity(vec2(m_Vel.x * 0.5f, -8.0f));  
      

    pChr->SetVehiclePosition(vec2(m_Pos.x, m_Pos.y - 48.0f));  
      

    m_Owner = -1;  
      

}

void CCar::CheckAndHandleSlope()  
{  
 
    int Direction = (m_Vel.x > 0) ? 1 : -1;  
      

    vec2 CheckPos = m_Pos + vec2(Direction * 64.0f, 0); 
      

    if(GameServer()->Collision()->CheckPoint(CheckPos.x, CheckPos.y))  
    {  
 
        for(int Height = 1; Height <= 2; Height++)  
        {  
            vec2 TopPos = vec2(CheckPos.x, m_Pos.y - Height * 32.0f);  
              
 
            if(!GameServer()->Collision()->TestBox(TopPos, vec2(31.0f * 3, 16.0f)))  
            {  

                m_Pos = TopPos;  
                m_Vel.y = 0; 
                dbg_msg("car", "Vehicle teleported over slope, height: %d", Height);  
                return;  
            }  
        }  
    }  
}

void CCar::CheckZombieCollision()  
{  

    CEntity *apEnts[MAX_CLIENTS];  
    int Num = GameWorld()->FindEntities(m_Pos, 48.0f, apEnts, MAX_CLIENTS, CGameWorld::ENTTYPE_CHARACTER);  
      
    for(int i = 0; i < Num; i++)  
    {  
        CCharacter *pTarget = static_cast<CCharacter *>(apEnts[i]);  
        if(!pTarget || !pTarget->IsAlive())  
            continue;  
              

        CGameControllerBausur *pController = (CGameControllerBausur*)GameServer()->m_pController;  
        if(pController->IsInfected(pTarget->GetPlayer()->GetCid()))  
        {  

            pTarget->Die(m_Owner, WEAPON_WORLD, true);  
              

            TakeDamage(2);  
              
            dbg_msg("car", "Vehicle hit zombie, health: %d", m_Health);  
            break; 
        }  
    }  
}

void CCar::SendHealthBroadcast()  
{  
    if(m_Owner >= 0)  
    {  
        char aBuf[64];  
        if(m_IsExploding)  
        {  
            int SecondsLeft = (m_ExplodeCountdown + Server()->TickSpeed() - 1) / Server()->TickSpeed();  
            str_format(aBuf, sizeof(aBuf), "载具即将爆炸: %d秒", SecondsLeft);  
        }  
        else  
        {  
            str_format(aBuf, sizeof(aBuf), "载具血量: %d / %d", m_Health, m_MaxHealth);  
        }  
        GameServer()->SendPriorityBroadcast(aBuf, m_Owner, 3, 1);  
    }  
}

void CCar::TakeDamage(int Damage)  
{  
    if(m_IsExploding) 
        return;  
          
    m_Health = maximum(0, m_Health - Damage);  
      
    if(m_Health <= 0)  
    {  
        StartExplodeCountdown();  
    }  
}  
  
void CCar::StartExplodeCountdown()  
{  
    m_IsExploding = true;  
    m_ExplodeCountdown = Server()->TickSpeed() * 3;   
    m_ExplodeStartTick = Server()->Tick();  
      
    dbg_msg("car", "Vehicle starting explosion countdown: %d ticks", m_ExplodeCountdown);  
} 
  
void CCar::Explode()  
{  

    GameServer()->CreateExplosion(m_Pos, -1, WEAPON_GRENADE, false, -1,   
                                 CClientMask().set(), CClientMask().set());  
      

    CEntity *apEnts[MAX_CLIENTS];  
    int Num = GameWorld()->FindEntities(m_Pos, 135.0f, apEnts, MAX_CLIENTS, CGameWorld::ENTTYPE_CHARACTER);  
      
    for(int i = 0; i < Num; i++)  
    {  
        CCharacter *pTarget = static_cast<CCharacter *>(apEnts[i]);  
        if(!pTarget || !pTarget->IsAlive())  
            continue;  
              
        CGameControllerBausur *pController = (CGameControllerBausur*)GameServer()->m_pController;  
          
  
        if(pTarget->GetPlayer()->GetCid() == m_Owner ||   
           pController->IsInfected(pTarget->GetPlayer()->GetCid()))  
        {  
            pTarget->Die(-1, WEAPON_GRENADE, true);  
        }  
    }  
      
    dbg_msg("car", "Vehicle exploded!");  
      

    GameWorld()->RemoveEntity(this);  
}

void CCar::VehicleMoveBox(vec2 *pInoutPos, vec2 *pInoutVel, vec2 Size, vec2 Elasticity)  
{  
    vec2 Pos = *pInoutPos;  
    vec2 Vel = *pInoutVel;  
      
    float Distance = length(Vel);  
    int Max = (int)Distance;  
      
    if(Distance > 0.00001f)  
    {  
        float Fraction = 1.0f / (float)(Max + 1);  
        float ElasticityX = std::clamp(Elasticity.x, -1.0f, 1.0f);  
        float ElasticityY = std::clamp(Elasticity.y, -1.0f, 1.0f);  
          
        for(int i = 0; i <= Max; i++)  
        {  
            if(Vel == vec2(0, 0))  
                break;  
                  
            vec2 NewPos = Pos + Vel * Fraction;  
              
            if(NewPos == Pos)  
                break;  
                  
            if(VehicleTestBox(NewPos, Size))  
            {  
                int Hits = 0;  
                  
                if(VehicleTestBox(vec2(Pos.x, NewPos.y), Size))  
                {  
                    NewPos.y = Pos.y;  
                    Vel.y *= -ElasticityY;  
                    Hits++;  
                }  
                  
                if(VehicleTestBox(vec2(NewPos.x, Pos.y), Size))  
                {  
                    NewPos.x = Pos.x;  
                    Vel.x *= -ElasticityX;  
                    Hits++;  
                }  
                  
                if(Hits == 0)  
                {  
                    NewPos.y = Pos.y;  
                    Vel.y *= -ElasticityY;  
                    NewPos.x = Pos.x;  
                    Vel.x *= -ElasticityX;  
                }  
            }  
              
            Pos = NewPos;  
        }  
    }  
      
    *pInoutPos = Pos;  
    *pInoutVel = Vel;  
}  
  
bool CCar::VehicleTestBox(vec2 Pos, vec2 Size) 
{  
    Size *= 0.5f;  

    if(GameServer()->Collision()->CheckPointForVehicle(Pos.x - Size.x, Pos.y - Size.y))  
        return true;  
    if(GameServer()->Collision()->CheckPointForVehicle(Pos.x + Size.x, Pos.y - Size.y))  
        return true;  
    if(GameServer()->Collision()->CheckPointForVehicle(Pos.x - Size.x, Pos.y + Size.y))  
        return true;  
    if(GameServer()->Collision()->CheckPointForVehicle(Pos.x + Size.x, Pos.y + Size.y))  
        return true;  
    return false;  
}

void CCar::Reset()
{
	GameWorld()->RemoveEntity(this); 
}

