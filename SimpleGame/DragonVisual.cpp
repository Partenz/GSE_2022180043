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
    ArtDrawRequest dragon;
    dragon.asset = "Arcadion";
    dragon.origin = origin;
    dragon.zoom = zoom;
    // Match the OBJ's +X facing and approximately 480-pixel neutral span at zoom 1.
    dragon.yaw = 1.57079633f;
    dragon.scale = 0.245f;
    dragon.heightOffset = flying ? 80.0f : 0.0f;
    dragon.fadeOccluder = fadePlayer;
    dragon.animation.Play(flying ? "Fly_Idle" : "Idle");
    dragon.animation.time = time;
    if (flying && renderer.DrawArtAsset(dragon))
    {
        return;
    }
    if (renderer.DrawObjModel(origin, zoom, time, quest, weakSpotOpen, playerFeet, fadePlayer))
    {
        return;
    }
    if (!flying && renderer.DrawArtAsset(dragon))
    {
        if (weakSpotOpen && quest >= 30 && quest <= 32)
        {
            renderer.Text(origin.x - 30 * zoom,
                          origin.y - 100 * zoom,
                          L"약점 노출",
                          {1.0f, 0.65f, 0.4f});
        }
        return;
    }
    renderer.Text(origin.x - 90 * zoom,
                  origin.y - 70 * zoom,
                  L"아르카디온 모델 로드 실패 · 콘솔 확인",
                  {1.0f, 0.65f, 0.4f});
}
