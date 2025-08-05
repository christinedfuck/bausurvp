#include "shield.h"  
#include <game/server/gamecontext.h>  
#include <game/generated/protocol.h>  
  
CShield::CShield(CGameWorld *pGameWorld, vec2 BaseCenter, int BaseIndex, float InitialAngle) :  
    CEntity(pGameWorld, CGameWorld::ENTTYPE_PICKUP, BaseCenter, 16.0f)  
{  
    m_ForBaseIndex = BaseIndex;  
    m_Angle = InitialAngle;  
    m_BaseRadius = 20 * 32.0f; 
    m_BaseCenter = BaseCenter;  
      
    UpdatePosition(m_Angle);  
    GameWorld()->InsertEntity(this);  
}  
  
CShield::~CShield()  
{  
    //哈哈哈。
}  
  
void CShield::UpdatePosition(float NewAngle)  
{  
    m_Angle = NewAngle;  
    m_Pos = m_BaseCenter + vec2(cos(m_Angle) * m_BaseRadius, sin(m_Angle) * m_BaseRadius);  
}  
  
void CShield::Tick()  
{  

}  
  
void CShield::Snap(int SnappingClient)  
{  
    if(NetworkClipped(SnappingClient))  
        return;  
  
    CNetObj_Pickup *pP = static_cast<CNetObj_Pickup *>(Server()->SnapNewItem(NETOBJTYPE_PICKUP, GetId(), sizeof(CNetObj_Pickup)));  
    if(!pP)  
        return;  
  
    pP->m_X = round_to_int(m_Pos.x);  
    pP->m_Y = round_to_int(m_Pos.y);  
    pP->m_Type = POWERUP_ARMOR; 
    pP->m_Subtype = 0;  
}  
  
void CShield::Reset()  
{  
    m_MarkedForDestroy = true;  
}