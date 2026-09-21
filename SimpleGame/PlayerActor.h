#pragma once
#include "WorldActor.h"
#include "PlayerProgress.h"

class PlayerActor : public WorldActor
{
public:

    explicit PlayerActor(World& world);
    void Update(float dt) override;
    void Draw(Renderer& renderer) const override;

    void SetInput(float x, float y, bool run)
    {
        m_InputX = x;
        m_InputY = y;
        m_Running = run;
    }

    PlayerProgress progress;

private:

    float m_InputX = 0.0f;
    float m_InputY = 0.0f;
    bool m_Running = false;
};
