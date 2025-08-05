#include "interactive_shield.h"  
#include <game/server/gamecontext.h>  
#include <game/server/player.h>  
  
CInteractiveShield::CInteractiveShield(CGameWorld *pGameWorld, vec2 Pos) :  
    CEntity(pGameWorld, CGameWorld::ENTTYPE_PICKUP, Pos, 32),  
    m_MarkedForDestroy(false)  
{  
    GameWorld()->InsertEntity(this);  
}  
  
void CInteractiveShield::Reset()  
{  
    m_MarkedForDestroy = true;  
}  
  
void CInteractiveShield::Tick()  
{  
    if(this == nullptr || m_MarkedForDestroy)  
        return;  
}  
  
void CInteractiveShield::Snap(int SnappingClient)  
{  
    if(NetworkClipped(SnappingClient) || m_MarkedForDestroy)  
        return;  
          
    CNetObj_Pickup *pP = static_cast<CNetObj_Pickup *>(Server()->SnapNewItem(NETOBJTYPE_PICKUP, GetId(), sizeof(CNetObj_Pickup)));  
    if(!pP)  
        return;  
          
    pP->m_X = (int)m_Pos.x;  
    pP->m_Y = (int)m_Pos.y;  
    pP->m_Type = POWERUP_ARMOR; // 显示为护甲图标  
    pP->m_Subtype = 0;  
}