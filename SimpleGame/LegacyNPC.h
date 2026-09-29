#pragma once
#include "WorldActors.h"
#include "LifeRecord.h"

class LegacyNPC : public NPCActor
{
public:

    explicit LegacyNPC(World& world);
    void Draw(Renderer& renderer) const override;
    void Update(float dt) override;
    std::wstring Dialogue() const override;
    float personalAge = 0;

    std::wstring InteractionLabel() const override
    {
        return L"E / 이전 삶의 기록";
    }

    float InteractionHeight() const override
    {
        return 75.0f;
    }

    int generation = 1;
    int level = 1;
    int weaponRank = 0;
    LifeRecord record;
    std::wstring personality;
    std::wstring pattern;
    std::wstring emotion;
};
