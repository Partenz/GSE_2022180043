#include "stdafx.h"
#include "DragonVisual.h"
#include "Renderer.h"

void DragonVisual::Draw(Renderer& renderer,
                        Point origin,
                        float zoom,
                        float time,
                        int quest,
                        bool weakSpotOpen,
                        Point playerFeet,
                        bool fadePlayer)
{
    const bool flying = quest < 4 || quest == 30;
    renderer.Ellipse(origin,
                     (flying ? 135 : 100) * zoom,
                     34 * zoom,
                     {0.015f, 0.025f, 0.035f, flying ? 0.19f : 0.30f, 0});
    if (flying)
    {
        ArtDrawRequest flight;
        flight.asset = "Arcadion";
        flight.origin = origin;
        flight.zoom = zoom;
        // Match the OBJ's +X facing and approximately 480-pixel neutral span at zoom 1.
        flight.yaw = 1.57079633f;
        flight.scale = 0.245f;
        flight.heightOffset = 80.0f;
        flight.fadeOccluder = fadePlayer;
        flight.animation.Play("Fly_Idle");
        flight.animation.time = time;
        if (renderer.DrawArtAsset(flight))
        {
            return;
        }
    }
    if (!renderer.DrawObjModel(origin, zoom, time, quest, weakSpotOpen, playerFeet, fadePlayer))
    {
        renderer.Text(origin.x - 90 * zoom,
                      origin.y - 70 * zoom,
                      L"아르카디온 OBJ 로드 실패 · 콘솔 확인",
                      {1.0f, 0.65f, 0.4f});
    }
}
