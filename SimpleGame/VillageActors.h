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
    void TakeDamage(float amount) override;
    std::wstring InteractionLabel() const override;
    CitizenState state;
    void RefreshDialogue();
    void RestoreState(const CitizenState& saved);

private:

    bool m_FirstMeeting = true;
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

enum class VillageFacilityKind
{
    Garden,
    MarketSquare,
    MarketStall,
    BellTower,
    TowerSquare,
    PrimalAltar,
    PrimalAltarCourt,
    PrimalAltarRecord,
    PrimalAltarGatePillar
};

// Independent pieces retain scene depth sorting and cached primitive batching.
class VillageFacilityActor : public WorldActor
{
public:

    VillageFacilityActor(World& world,
                         VillageFacilityKind kind,
                         double x,
                         double y,
                         int variant = 0,
                         int quarterTurns = 0);
    void Draw(Renderer& renderer) const override;

private:

    VillageFacilityKind m_Kind;
    int m_Variant;
    int m_QuarterTurns;
    friend class World;
};
