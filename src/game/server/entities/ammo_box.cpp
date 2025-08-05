#include "ammo_box.h"  
#include <game/server/gamecontext.h>  
#include <game/server/player.h>  
#include <game/generated/protocol.h>  
#include <game/server/gamemodes/bausur/bausur.h>  
#include "character.h"  
  
CAmmoBox::CAmmoBox(CGameWorld *pGameWorld, vec2 Pos, vec2 TargetPos) :  
    CEntity(pGameWorld, CGameWorld::ENTTYPE_LASER, Pos, 48.0f), 
    m_IsLanded(false),  
    m_AmmoCount(3),  
    m_TargetPos(TargetPos),  
    m_FallSpeed(2.0f),  
    m_LastUseTick(0)  
{  

    for(int i = 0; i < 15; i++)  
        m_LaserIDs[i] = Server()->SnapNewId();  
      
    GameWorld()->InsertEntity(this);  
}  
  
CAmmoBox::~CAmmoBox()  
{  

    for(int i = 0; i < 15; i++)  
        Server()->SnapFreeId(m_LaserIDs[i]);  
}  
  
void CAmmoBox::Reset()  
{  
    m_MarkedForDestroy = true;  
}  
  
void CAmmoBox::Tick()  
{  
    if(m_MarkedForDestroy)  
        return;  
      
 
    if(!m_IsLanded)  
    {  
        UpdatePosition();  
    }  
}  
  
void CAmmoBox::UpdatePosition()  
{  
    if(m_IsLanded)  
        return;  
      
    vec2 NewPos = vec2(m_Pos.x, m_Pos.y + m_FallSpeed);  
      

    bool HitGround = GameServer()->Collision()->TestBox(NewPos, vec2(96.0f, 96.0f));  
    bool ReachedTarget = NewPos.y >= m_TargetPos.y;  
      
    if(HitGround || ReachedTarget)  
    {  

        if(HitGround)  
        {  

            while(GameServer()->Collision()->TestBox(vec2(m_Pos.x, NewPos.y), vec2(96.0f, 96.0f)) && NewPos.y > m_Pos.y - 100.0f)  
            {  
                NewPos.y -= 1.0f;  
            }  
        }  
          
        m_Pos = NewPos;  
        m_IsLanded = true;  
          
        // 播放着陆音效  
        GameServer()->CreateSound(m_Pos, SOUND_GRENADE_EXPLODE);  
    }  
    else  
    {  
        m_Pos = NewPos;  
    }  
}  
  
void CAmmoBox::OnHammerHit(int ClientId)  
{  

    if(!CanBeUsed())  
        return;  
      
    // 检查冷却时间  
    if(Server()->Tick() - m_LastUseTick < USE_COOLDOWN)  
        return;  
      
    // 补充弹药  
    RefillPlayerAmmo(ClientId);  
      
    // 减少弹药箱内的雪花数量  
    m_AmmoCount--;  
      
    // 播放使用音效  
    GameServer()->CreateSound(m_Pos, SOUND_PICKUP_ARMOR);  
      
    // 更新最后使用时间  
    m_LastUseTick = Server()->Tick();  
      
 
    if(m_AmmoCount <= 0)  
    {  
        GameServer()->CreateSound(m_Pos, SOUND_GRENADE_EXPLODE);  
        m_MarkedForDestroy = true;  
    }  
}  
  
void CAmmoBox::RefillPlayerAmmo(int ClientId)    
{    
    CPlayer *pPlayer = GameServer()->m_apPlayers[ClientId];    
    if(!pPlayer)    
        return;    
        
    CCharacter *pChr = pPlayer->GetCharacter();    
    if(!pChr || !pChr->IsAlive())    
        return;    
        
 
    CGameControllerBausur *pController = (CGameControllerBausur*)GameServer()->m_pController;    
    if(!pController)    
        return;    
        
   
    for(int i = 0; i < NUM_WEAPONS; i++)    
    {    
        if(!pChr->GetWeaponGot(i))    
            continue;    
          
 
        if(i == WEAPON_HAMMER)  
            continue;  
            
        int MaxAmmo = 10;    
            
  
        if(i == WEAPON_GRENADE)  
        {  

            if(pController->IsBlackholeMode(ClientId))  
            {  
   
                int BlackholeLevel = pController->GetPlayerWeaponLevel(ClientId, WEAPON_GRENADE);  
                MaxAmmo = pController->GetBlackholeAmmo(BlackholeLevel);  
            }  
            else if(pController->IsLandmineMode(ClientId))  
            {  
 
                MaxAmmo = 1;  
            }  
            else  
            {  

                MaxAmmo = 10;  
            }  
        }  
            
  
        pChr->SetWeaponAmmo(i, MaxAmmo);    
    }    
        
 
    char aBuf[128];    
    str_format(aBuf, sizeof(aBuf), "弹药箱补充完成！剩余使用次数：%d", m_AmmoCount - 1);    
    GameServer()->SendChatTarget(ClientId, aBuf);    
}
  
void CAmmoBox::Snap(int SnappingClient)  
{  
    if(NetworkClipped(SnappingClient) || m_MarkedForDestroy)  
        return;  
      
    CreateBoxLasers();  
    if(!m_IsLanded)  
        CreateParachuteLasers();  
    CreateGrenadeLasers(); 
}  
  
void CAmmoBox::CreateBoxLasers()  
{  
    int SnappingClientVersion = GameServer()->GetClientVersion(-1);  
    float BoxSize = 96.0f;  
    float HalfSize = BoxSize / 2.0f;  
      
  
    vec2 RenderPos = vec2(m_Pos.x, m_Pos.y - 8.0f);  

    // 外框 - 上边  
    GameServer()->SnapLaserObject(CSnapContext(SnappingClientVersion), m_LaserIDs[0],  
        vec2(RenderPos.x - HalfSize, RenderPos.y - HalfSize),  
        vec2(RenderPos.x + HalfSize, RenderPos.y - HalfSize),  
        Server()->Tick(), -1, LASERTYPE_DOOR, 0, 0);  
      
    // 外框 - 下边  
    GameServer()->SnapLaserObject(CSnapContext(SnappingClientVersion), m_LaserIDs[1],  
        vec2(RenderPos.x - HalfSize, RenderPos.y + HalfSize),  
        vec2(RenderPos.x + HalfSize, RenderPos.y + HalfSize),  
        Server()->Tick(), -1, LASERTYPE_DOOR, 0, 0);  
      
    // 外框 - 左边  
    GameServer()->SnapLaserObject(CSnapContext(SnappingClientVersion), m_LaserIDs[2],  
        vec2(RenderPos.x - HalfSize, RenderPos.y - HalfSize),  
        vec2(RenderPos.x - HalfSize, RenderPos.y + HalfSize),  
        Server()->Tick(), -1, LASERTYPE_DOOR, 0, 0);  
      
    // 外框 - 右边  
    GameServer()->SnapLaserObject(CSnapContext(SnappingClientVersion), m_LaserIDs[3],  
        vec2(RenderPos.x + HalfSize, RenderPos.y - HalfSize),  
        vec2(RenderPos.x + HalfSize, RenderPos.y + HalfSize),  
        Server()->Tick(), -1, LASERTYPE_DOOR, 0, 0);  
      
    // 内部网格线 - 垂直线  
    float GridSize = BoxSize / 3.0f;  
    GameServer()->SnapLaserObject(CSnapContext(SnappingClientVersion), m_LaserIDs[4],  
        vec2(RenderPos.x - HalfSize + GridSize, RenderPos.y - HalfSize),  
        vec2(RenderPos.x - HalfSize + GridSize, RenderPos.y + HalfSize),  
        Server()->Tick(), -1, LASERTYPE_DOOR, 0, 0);  
      
    GameServer()->SnapLaserObject(CSnapContext(SnappingClientVersion), m_LaserIDs[5],  
        vec2(RenderPos.x - HalfSize + GridSize * 2, RenderPos.y - HalfSize),  
        vec2(RenderPos.x - HalfSize + GridSize * 2, RenderPos.y + HalfSize),  
        Server()->Tick(), -1, LASERTYPE_DOOR, 0, 0);  
      
    // 内部网格线 - 水平线  
    GameServer()->SnapLaserObject(CSnapContext(SnappingClientVersion), m_LaserIDs[6],  
        vec2(RenderPos.x - HalfSize, RenderPos.y - HalfSize + GridSize),  
        vec2(RenderPos.x + HalfSize, RenderPos.y - HalfSize + GridSize),  
        Server()->Tick(), -1, LASERTYPE_DOOR, 0, 0);  
      
    GameServer()->SnapLaserObject(CSnapContext(SnappingClientVersion), m_LaserIDs[7],  
        vec2(RenderPos.x - HalfSize, RenderPos.y - HalfSize + GridSize * 2),  
        vec2(RenderPos.x + HalfSize, RenderPos.y - HalfSize + GridSize * 2),  
        Server()->Tick(), -1, LASERTYPE_DOOR, 0, 0);  
}  
  
void CAmmoBox::CreateParachuteLasers()  
{  
    int SnappingClientVersion = GameServer()->GetClientVersion(-1);  
    float ParachuteHeight = 96.0f;   
    float ParachuteWidth = 120.0f;    
      
    // 降落伞顶部弧线  
    GameServer()->SnapLaserObject(CSnapContext(SnappingClientVersion), m_LaserIDs[8],  
        vec2(m_Pos.x - ParachuteWidth/2, m_Pos.y - ParachuteHeight),  
        vec2(m_Pos.x, m_Pos.y - ParachuteHeight - 24.0f),  
        Server()->Tick(), -1, LASERTYPE_FREEZE, 0, 0);  
      
    GameServer()->SnapLaserObject(CSnapContext(SnappingClientVersion), m_LaserIDs[9],  
        vec2(m_Pos.x, m_Pos.y - ParachuteHeight - 24.0f),  
        vec2(m_Pos.x + ParachuteWidth/2, m_Pos.y - ParachuteHeight),  
        Server()->Tick(), -1, LASERTYPE_FREEZE, 0, 0);  
      
    // 降落伞连接线  
    GameServer()->SnapLaserObject(CSnapContext(SnappingClientVersion), m_LaserIDs[10],  
        vec2(m_Pos.x - ParachuteWidth/2, m_Pos.y - ParachuteHeight),  
        vec2(m_Pos.x - 48.0f, m_Pos.y - 48.0f),  
        Server()->Tick(), -1, LASERTYPE_FREEZE, 0, 0);  
      
    GameServer()->SnapLaserObject(CSnapContext(SnappingClientVersion), m_LaserIDs[11],  
        vec2(m_Pos.x + ParachuteWidth/2, m_Pos.y - ParachuteHeight),  
        vec2(m_Pos.x + 48.0f, m_Pos.y - 48.0f),  
        Server()->Tick(), -1, LASERTYPE_FREEZE, 0, 0);  
}  
  
void CAmmoBox::CreateGrenadeLasers()  
{  
    int SnappingClientVersion = GameServer()->GetClientVersion(-1);  
      

    for(int i = 0; i < m_AmmoCount && i < 3; i++)  
    {  
        vec2 GrenadePos;  
        switch(i)  
        {  
            case 0: GrenadePos = vec2(m_Pos.x - 24.0f, m_Pos.y - 8.0f); break; 
            case 1: GrenadePos = vec2(m_Pos.x, m_Pos.y - 8.0f); break;  
            case 2: GrenadePos = vec2(m_Pos.x + 24.0f, m_Pos.y - 8.0f); break;  
        }  
          

        GameServer()->SnapLaserObject(CSnapContext(SnappingClientVersion),   
            m_LaserIDs[12 + i], 
            GrenadePos, GrenadePos, 
            Server()->Tick(), -1,
            LASERTYPE_FREEZE, 0, 0);  
    }  
}