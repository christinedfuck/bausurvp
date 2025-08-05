
#ifndef GAME_SERVER_ENTITIES_HEART_H  
#define GAME_SERVER_ENTITIES_HEART_H  
  
#include <game/server/entity.h>  

class CPlayer;  
class CCharacter;

class CHeart : public CEntity  
{  
public:  
    CHeart(CGameWorld *pGameWorld, vec2 Pos, int ForClientId, int HeartIndex);  
      
    void Reset() override;  
    void Tick() override;  
    void Snap(int SnappingClient) override;  
    bool IsDestroyed() const {   
        if(this == nullptr) return true;  
        return m_MarkedForDestroy;   
    }  
    
    int GetForClientId() const
    {
	    if(m_MarkedForDestroy)
		    return -1;
	    return m_ForClientId;
    }  

private:  
    int m_ForClientId;  
    bool m_Destroyed;   
    int m_HeartIndex; 
    vec2 CalculateHeartOffset(vec2 PlayerPos); 
};
#endif