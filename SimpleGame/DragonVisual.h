#pragma once
#include "RenderTypes.h"
class Renderer;

// Supplied Blender asset, exported as OBJ and cached on the GPU.
class DragonVisual
{
public:

    static void Draw(Renderer& renderer,
                     Point origin,
                     float zoom,
                     float time,
                     int quest,
                     bool weakSpotOpen,
                     Point playerFeet,
                     bool fadePlayer);
};