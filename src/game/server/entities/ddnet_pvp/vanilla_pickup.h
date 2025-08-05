/* (c) Magnus Auvinen. See licence.txt in the root of the distribution for more information. */
/* If you are missing that file, acquire a complete release at teeworlds.com.                */
#ifndef GAME_SERVER_ENTITIES_DDNET_PVP_VANILLA_PICKUP_H
#define GAME_SERVER_ENTITIES_DDNET_PVP_VANILLA_PICKUP_H

#include <game/server/entity.h>

class CVanillaPickup : public CEntity
{
public:
	static const int ms_CollisionExtraSize = 6;

	CVanillaPickup(CGameWorld *pGameWorld, int Type, int SubType = 0, int Layer = 0, int Number = 0, vec2 InitialVelocity = vec2(0, 0), int LifeTime = -1);  

	void Reset() override;
	void Tick() override;
	void TickPaused() override;
	void Snap(int SnappingClient) override;

	int Type() const { return m_Type; }
	int Subtype() const { return m_Subtype; }
	void SetDisplayOnly(bool DisplayOnly) { m_DisplayOnly = DisplayOnly; }  
    bool IsDisplayOnly() const { return m_DisplayOnly; } 

private:
	int m_Type;
	int m_Subtype;
	int m_SpawnTick;
    int m_LifeTime; 

	// DDRace
	bool m_DisplayOnly = false;
	void Move();
	vec2 m_Core;
};

#endif
