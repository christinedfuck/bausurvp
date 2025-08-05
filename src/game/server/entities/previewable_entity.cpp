#include "previewable_entity.h"  
#include "character.h"
#include <game/server/gamecontext.h>  
#include <game/server/player.h>  
  
CPreviewableEntity::CPreviewableEntity(CGameWorld *pGameWorld, int ObjType, vec2 Pos, int OwnerId, vec2 PreviewSize) :  
    CEntity(pGameWorld, ObjType, Pos),  
    m_State(STATE_PREVIEW),  
    m_OwnerId(OwnerId),  
    m_PreviewSize(PreviewSize),  
    m_PreviewColor(0),  
    m_ShowToAllClients(false)  ,
    m_AllowReEdit(true) ,
    m_LastClickTick(0),  
    m_IsReEditing(false),
    m_LastPlacedTick(0),                
    m_PlaceCooldown(Server()->TickSpeed() * 3),  
    m_ClickCooldown(Server()->TickSpeed() / 2) 
{  
    // 为边框激光分配ID  
    for(int i = 0; i < 4; i++)  
        m_LaserIds[i] = Server()->SnapNewId();  
          
    GameWorld()->InsertEntity(this);  
}  
  
CPreviewableEntity::~CPreviewableEntity()  
{  
    // 释放激光ID  
    for(int i = 0; i < 4; i++)  
        Server()->SnapFreeId(m_LaserIds[i]);  
}  
  
void CPreviewableEntity::Reset()  
{  
    CancelPreview();  
}  
  
bool CPreviewableEntity::CanPlaceAt(vec2 Pos)  
{  

    if(GameLayerClipped(Pos))  
        return false;  
          

    vec2 HalfSize = m_PreviewSize * 0.5f;  
      

    vec2 Corners[4] = {  
        Pos + vec2(-HalfSize.x, -HalfSize.y),  
        Pos + vec2(HalfSize.x, -HalfSize.y),  
        Pos + vec2(HalfSize.x, HalfSize.y),  
        Pos + vec2(-HalfSize.x, HalfSize.y)  
    };  
      
    for(int i = 0; i < 4; i++)  
    {  
        if(Collision()->CheckPoint(Corners[i]))  
            return false;  
    }  
      
    return true;  
}  
  
void CPreviewableEntity::OnPreviewUpdate(vec2 MousePos)  
{  
    if(m_State != STATE_PREVIEW)  
        return;  
      

    if(distance(m_Pos, MousePos) < 8.0f)  
        return;  
          

    if(CanPlaceAt(MousePos))  
        m_Pos = MousePos;  
}
  
void CPreviewableEntity::Tick()  
{  
    if(m_State == STATE_PREVIEW)  
    {  
 
        if(!IsValidOwner())  
        {  
            CancelPreview();  
            return;  
        }  
  
        CPlayer *pPlayer = GameServer()->m_apPlayers[m_OwnerId];  
        if(pPlayer && pPlayer->GetCharacter())  
        {  
 
            vec2 MouseWorldPos = CalculateMouseWorldPosition(pPlayer->GetCharacter());  
            OnPreviewUpdate(MouseWorldPos);  
  

            if(m_IsReEditing)  
            {  
 
                if(!(pPlayer->GetCharacter()->GetCore().m_Input.m_Fire & 1))  
                {  
                    m_IsReEditing = false;  
                }  
                return;   
            }  
  

            if(pPlayer->GetCharacter()->GetCore().m_Input.m_Fire & 1)  
            {  
                ConfirmPlacement();  
            }  
        }  
    }   
    else if(m_State == STATE_PLACED && m_AllowReEdit)  
    {  
        // 权限检查  
        if(!IsValidOwner())  
            return;  
  
        CPlayer *pPlayer = GameServer()->m_apPlayers[m_OwnerId];  
        if(!pPlayer || !pPlayer->GetCharacter() || !pPlayer->GetCharacter()->IsAlive())  
            return;  
  
        // 检查放置后冷却时间  
        if(Server()->Tick() - m_LastPlacedTick < m_PlaceCooldown)  
            return;  
  
        // 检查点击冷却时间  
        if(Server()->Tick() - m_LastClickTick < m_ClickCooldown)  
            return;  
  
        vec2 MouseWorldPos = CalculateMouseWorldPosition(pPlayer->GetCharacter());  
          
        if(IsMouseOverEntity(MouseWorldPos) &&   
           (pPlayer->GetCharacter()->GetCore().m_Input.m_Fire & 1))  
        {  
            m_LastClickTick = Server()->Tick();  
            SaveCurrentState();  
            EnterReEditMode();  
        }  
    }  
}

void CPreviewableEntity::DrawPreviewBorder(int SnappingClient)  
{  
    vec2 HalfSize = m_PreviewSize * 0.5f;  
    vec2 Corners[4] = {  
        m_Pos + vec2(-HalfSize.x, -HalfSize.y), // 左上  
        m_Pos + vec2(HalfSize.x, -HalfSize.y),  // 右上  
        m_Pos + vec2(HalfSize.x, HalfSize.y),   // 右下  
        m_Pos + vec2(-HalfSize.x, HalfSize.y)   // 左下  
    };  
      
    // 绘制4条边的激光  
    for(int i = 0; i < 4; i++)  
    {  
        int NextIndex = (i + 1) % 4;  
        GameServer()->SnapLaserObject(  
            CSnapContext(GameServer()->GetClientVersion(SnappingClient)),  
            m_LaserIds[i],   
            Corners[i],   
            Corners[NextIndex],   
            Server()->Tick(),   
            -1,   
            LASERTYPE_RIFLE,   
            0,   
            m_PreviewColor  
        );  
    }  
}  
  
void CPreviewableEntity::Snap(int SnappingClient)  
{  
    if(NetworkClipped(SnappingClient))  
        return;  
          
    if(m_State == STATE_PREVIEW)  
    {  
        if(!m_ShowToAllClients && SnappingClient != m_OwnerId)  
            return;  
              
        DrawPreviewBorder(SnappingClient);  
    }  
    else if(m_State == STATE_PLACED && m_AllowReEdit && SnappingClient == m_OwnerId)  
    {  
        // 检查鼠标悬停状态  
        CPlayer *pPlayer = GameServer()->m_apPlayers[m_OwnerId];  
        if(pPlayer && pPlayer->GetCharacter())  
        {  
            vec2 MouseWorldPos = CalculateMouseWorldPosition(pPlayer->GetCharacter());  
            if(IsMouseOverEntity(MouseWorldPos))  
            {  
                DrawEditableBorder(SnappingClient);  
            }  
        }  
    }  
} 
  
void CPreviewableEntity::ConfirmPlacement()    
{    
    if(m_State != STATE_PREVIEW)    
        return;    
            
    if(!CanPlaceAt(m_Pos))    
        return;    
            
    m_State = STATE_PLACED;  
    m_LastPlacedTick = Server()->Tick();  // 记录放置时间  
    OnPlaced(); // 调用子类的放置回调    
}  
  
void CPreviewableEntity::CancelPreview()  
{  
    if(m_State != STATE_PREVIEW)  
        return;  
          
    OnPreviewDestroy(); // 调用子类的清理回调  
    m_MarkedForDestroy = true; // 标记为销毁  
}  
  
bool CPreviewableEntity::IsValidOwner()  
{  
    if(m_OwnerId < 0 || m_OwnerId >= MAX_CLIENTS)  
        return false;  
          
    CPlayer *pPlayer = GameServer()->m_apPlayers[m_OwnerId];  
    return pPlayer && pPlayer->GetCharacter() && pPlayer->GetCharacter()->IsAlive();  
}

vec2 CPreviewableEntity::CalculateMouseWorldPosition(CCharacter *pCharacter)  
{  
    if(!pCharacter)  
        return vec2(0, 0);  
      
    // 获取角色位置和鼠标目标位置  
    vec2 CharPos = pCharacter->GetPos();  
    vec2 MouseTarget = vec2(pCharacter->GetCore().m_Input.m_TargetX,   
                           pCharacter->GetCore().m_Input.m_TargetY);  
      

    vec2 MouseWorldPos = CharPos + MouseTarget;  
      
    return MouseWorldPos;  
}

bool CPreviewableEntity::IsMouseOverEntity(vec2 MousePos)  
{  
    vec2 HalfSize = m_PreviewSize * 0.5f;  
    return (MousePos.x >= m_Pos.x - HalfSize.x &&   
            MousePos.x <= m_Pos.x + HalfSize.x &&  
            MousePos.y >= m_Pos.y - HalfSize.y &&   
            MousePos.y <= m_Pos.y + HalfSize.y);  
}  
  
void CPreviewableEntity::EnterReEditMode()  
{  
    m_State = STATE_PREVIEW;  
    m_IsReEditing = true;  
    OnReEditStarted();  
}  
  
void CPreviewableEntity::DrawEditableBorder(int SnappingClient)  
{  
    vec2 HalfSize = m_PreviewSize * 0.5f;  
    vec2 Corners[4] = {  
        m_Pos + vec2(-HalfSize.x, -HalfSize.y),  
        m_Pos + vec2(HalfSize.x, -HalfSize.y),  
        m_Pos + vec2(HalfSize.x, HalfSize.y),  
        m_Pos + vec2(-HalfSize.x, HalfSize.y)  
    };  
      

    for(int i = 0; i < 4; i++)  
    {  
        int NextIndex = (i + 1) % 4;  
        GameServer()->SnapLaserObject(  
            CSnapContext(GameServer()->GetClientVersion(SnappingClient)),  
            m_LaserIds[i],  
            Corners[i],  
            Corners[NextIndex],  
            Server()->Tick(),  
            -1,  
            LASERTYPE_RIFLE,  
            0,  
            0xFFFF00  
        );  
    }  
}