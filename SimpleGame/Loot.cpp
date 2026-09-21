#include "stdafx.h"
#include "World.h"
#include <algorithm>
#include <cmath>

Loot::Loot(World& world, double x, double y, DropKind dropKind, int dropAmount)
    : WorldActor(world), kind(dropKind), amount(dropAmount)
{
    SetLocalPosition(x, y);
    drawOrder = 6;
    updateOrder = 40;
    tickEnabled = true;
}

void Loot::Update(float dt)
{
    if (m_World.m_Player->progress.dead)
    {
        return;
    }
    auto& loot = *this;
    loot.age += dt;
    double distance =
        std::hypot(loot.X() - m_World.m_Player->X(), loot.Y() - m_World.m_Player->Y());
    if (distance < m_World.m_Player->progress.MagnetRange())
    {
        Point direction;
        if (distance < 0.001)
        {
            direction = {0, 0};
        }
        else if (m_World.ClearShot(
                     loot.X(), loot.Y(), m_World.m_Player->X(), m_World.m_Player->Y()))
        {
            direction = {static_cast<float>((m_World.m_Player->X() - loot.X()) / distance),
                         static_cast<float>((m_World.m_Player->Y() - loot.Y()) / distance)};
        }
        else
        {
            direction = m_World.FlowDirection(loot.X(), loot.Y());
        }
        const double step = (std::min)(distance, 8.0 * dt);
        m_World.MoveUnit(loot, direction.x * step, direction.y * step);
        distance = std::hypot(loot.X() - m_World.m_Player->X(), loot.Y() - m_World.m_Player->Y());
    }

    if (distance < 0.45)
    {
        ++m_World.m_Player->progress.life.pickups;
        switch (loot.kind)
        {
        case DropKind::Soul:
            ++m_World.m_Player->progress.life.soulStones;
            m_World.GainExperience(loot.amount);
            break;
        case DropKind::Heal:
        {
            const float heal = (std::min)(static_cast<float>(loot.amount),
                                          m_World.m_Player->progress.MaxHealth() -
                                              m_World.m_Player->progress.health);
            m_World.m_Player->progress.health += heal;
            m_World.m_Player->progress.life.healing += heal;
            m_World.Notify(heal > 0 ? L"회복 물약을 습득해 체력을 회복했습니다."
                                    : L"회복 물약을 습득했습니다. 체력은 이미 가득합니다.");
        }
        break;
        case DropKind::Upgrade:
            m_World.m_Player->progress.weaponRank =
                (std::min)(20, m_World.m_Player->progress.weaponRank + loot.amount);
            ++m_World.m_Player->progress.life.upgrades;
            m_World.Notify(L"무기 강화 +" + std::to_wstring(m_World.m_Player->progress.weaponRank) +
                           L" · 공격력이 오르고 발사 간격이 줄었습니다.");
            break;
        }
        loot.amount = 0;
    }

    if (amount == 0 || age > 180.0f)
    {
        Destroy();
    }
}

void Loot::Draw(Renderer& r) const
{
    const auto& loot = *this;

    const Point p =
        m_World.Project(loot.X(), loot.Y(), 8 + std::sin(m_World.m_Time * 3 + loot.age) * 2);
    const float z = m_World.m_Zoom;
    const Color color = loot.kind == DropKind::Soul   ? Color{0.42f, 0.78f, 1.0f, 1.0f, 2.0f}
                        : loot.kind == DropKind::Heal ? Color{0.95f, 0.34f, 0.38f, 1.0f, 1.5f}
                                                      : Color{1.0f, 0.77f, 0.28f, 1.0f, 2.0f};
    if (loot.kind == DropKind::Heal)
    {
        r.Rect(p.x - 2 * z, p.y - 7 * z, 4 * z, 14 * z, color);
        r.Rect(p.x - 7 * z, p.y - 2 * z, 14 * z, 4 * z, color);
    }
    else
    {
        r.Polygon({{p.x, p.y - 8 * z}, {p.x + 6 * z, p.y}, {p.x, p.y + 8 * z}, {p.x - 6 * z, p.y}},
                  color);
        if (loot.kind == DropKind::Upgrade)
        {
            r.Line({p.x - 3 * z, p.y}, {p.x, p.y - 3 * z}, 2 * z, {0.35f, 0.25f, 0.10f});
            r.Line({p.x, p.y - 3 * z}, {p.x + 3 * z, p.y}, 2 * z, {0.35f, 0.25f, 0.10f});
        }
    }
}
