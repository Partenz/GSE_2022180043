#pragma once
#include "WorldActors.h"
#include "VillageState.h"
#include <vector>

class CitizenActor : public NPCActor
{
public:

    CitizenActor(World& world, int slot);
    void Update(float dt) override;
    void Draw(Renderer& renderer) const override;
    void Interact() override;
    std::wstring InteractionLabel() const override;
    CitizenState state;
    void RefreshDialogue();
    void RestoreState(const CitizenState& saved);

private:

    std::vector<Position2D> m_Route;
    Position2D m_Target{999, 999};
    float m_Repath = 0;
    bool Travel(Position2D destination, float dt);
    void ChangeAction(CitizenAction action);
};

// Festival-era market, hunting clearing, garden, forest boundary and intact bell tower.
class VillageSiteActor : public WorldActor
{
public:

    VillageSiteActor(World& world, int site);
    void Update(float dt) override;
    void Draw(Renderer& renderer) const override;

    bool CanInteract() const override
    {
        return true;
    }

    void Interact() override;
    std::wstring InteractionLabel() const override;
    int site;
};
