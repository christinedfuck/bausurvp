#ifndef GAME_SERVER_ENTITIES_INTERACTIVE_SHIELD_H  
#define GAME_SERVER_ENTITIES_INTERACTIVE_SHIELD_H  
  
#include <game/server/entity.h>  
  
class CInteractiveShield : public CEntity  
{  
public:  
    CInteractiveShield(CGameWorld *pGameWorld, vec2 Pos);  
      
    void Reset() override;  
    void Tick() override;  
    void Snap(int SnappingClient) override;  
      
    bool IsDestroyed() const {   
        if(this == nullptr) return true;    
        return m_MarkedForDestroy;   
    }  
  
private:  
    bool m_MarkedForDestroy;  
};  
  
#endif