//
// tunnel.h: level 9, the journey to the Earth (Tunnel.c)
//

#pragma once

enum			// tunnel.bg3d, see tools/make_tunnel.py
{
	TUNNEL_ObjType_Rock, TUNNEL_ObjType_IceRock, TUNNEL_ObjType_HotRock, TUNNEL_ObjType_Chunk, TUNNEL_ObjType_HyperCore,
	TUNNEL_ObjType_BoostRing, TUNNEL_ObjType_Cell
};

void PlayTunnel(void);								// the whole level: it loads, plays and cleans up
void DrawSoapBubble(const OGLPoint3D* centre, float radius, float clock, float alpha);		// in Player_Bubble.c
