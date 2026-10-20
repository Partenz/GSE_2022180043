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
    if (!renderer.DrawObjModel(origin, zoom, time, quest, weakSpotOpen, playerFeet, fadePlayer))
    {
        renderer.Text(origin.x - 90 * zoom,
                      origin.y - 70 * zoom,
                      L"아르카디온 OBJ 로드 실패 · 콘솔 확인",
                      {1.0f, 0.65f, 0.4f});
    }
}