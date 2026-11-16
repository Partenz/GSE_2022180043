#include "stdafx.h"
#include "World.h"
#include <algorithm>
#include <cmath>

Enemy::Enemy(World& world) : WorldActor(world)
{
    drawOrder = 5;
    updateOrder = 30;
    tickEnabled = true;
}

NPCActor* Enemy::FindNpcTarget(double searchRadius) const
{
    NPCActor* target = nullptr;
    for (auto* npc : m_World.m_Scene.FindAll<NPCActor>())
    {
        if (!npc->IsVisible() || (!npc->life.enabled && !dynamic_cast<CitizenActor*>(npc)))
        {
            continue;
        }
        const double distance = std::hypot(npc->X() - X(), npc->Y() - Y());
        if (distance < searchRadius && m_World.ClearShot(X(), Y(), npc->X(), npc->Y()))
        {
            target = npc;
            searchRadius = distance;
        }
    }
    return target;
}

void Enemy::Update(float dt)
{
    UpdateVisual(dt);
    if (m_World.m_Player->progress.dead)
    {
        return;
    }
    auto& enemy = *this;
    const auto& player = *m_World.m_Player;
    const double playerDistance = std::hypot(X() - player.X(), Y() - player.Y());
    const bool playerSafe = LevelOne::IsSafe(player.X(), player.Y());
    auto* npc = FindNpcTarget(playerSafe ? 6.0 : (std::min)(6.0, playerDistance));
    if (m_World.m_Level.cleared ||
        (!boss && (playerDistance > 22.0 || (!npc && !m_World.HasNavigationPath(X(), Y())))))
    {
        Destroy();
        return;
    }
    if (enemy.health <= 0.0f)
    {
        ++m_World.m_Player->progress.life.kills;
        const auto& quest = MainQuest(m_World.m_Story.quest);
        if (quest.task == StoryTask::Combat &&
            (m_World.m_Story.quest == 6 ? LevelOne::OnInvitationRoute(X(), Y())
                                        : std::hypot(X() - quest.x, Y() - quest.y) < 12))
        {
            m_World.m_Story.combatKills = (std::min)(100000, m_World.m_Story.combatKills + 1);
        }
        m_World.GainExperience(enemy.boss ? 40 : 3);
        m_World.SpawnLoot(enemy.X(), enemy.Y(), DropKind::Soul, enemy.boss ? 40 : 8);
        if (enemy.boss || m_World.m_Player->progress.life.kills % 4 == 0)
        {
            m_World.SpawnLoot(enemy.X(), enemy.Y(), DropKind::Heal, 30);
        }
        if (enemy.boss || m_World.m_Player->progress.life.kills % 5 == 0)
        {
            m_World.SpawnLoot(enemy.X(), enemy.Y(), DropKind::Upgrade, 1);
        }
        if (enemy.boss)
        {
            m_World.m_Level.cleared = true;
            m_World.m_SaveRequested = true;
            m_World.m_Scene.ClearChildren(m_World.m_EnemyRoot);
            m_World.Notify(
                L"레벨 1 완료! 잿빛 수호자를 쓰러뜨렸습니다. 남은 아이템을 모으고 자유롭게 "
                L"탐험하세요.");
        }
        enemy.Destroy();
        return;
    }

    enemy.hitFlash = (std::max)(0.0f, enemy.hitFlash - dt);
    enemy.attackTimer -= dt;
    if (!npc && (playerSafe || playerDistance > 22.0))
    {
        m_TargetId = 0;
        enemy.windup = 0.0f;
        return;
    }

    const Actor& target = npc ? static_cast<const Actor&>(*npc) : static_cast<const Actor&>(player);
    const Position2D offset{target.X() - X(), target.Y() - Y()};
    const double distance = std::hypot(offset.x, offset.y);
    if (m_TargetId != target.Id())
    {
        if (m_TargetId != 0 || npc)
        {
            enemy.windup = 0.0f;
        }
        m_TargetId = target.Id();
    }
    const auto damageTarget = [&](float amount)
    {
        if (npc)
        {
            npc->TakeDamage(amount);
        }
        else
        {
            m_World.DamagePlayer(amount);
        }
    };

    if (enemy.boss && enemy.windup > 0.0f)
    {
        enemy.windup -= dt;
        if (enemy.windup <= 0.0f)
        {
            if (distance < 2.6 &&
                m_World.ClearShot(X(), Y(), target.X(), target.Y()))
            {
                damageTarget(24.0f);
            }
            enemy.attackTimer = enemy.health < enemy.maxHealth * 0.5f ? 2.2f : 3.2f;
        }
    }
    else if (enemy.boss && distance < 3.1 && enemy.attackTimer <= 0.0f)
    {
        enemy.windup = 1.0f;
    }
    else
    {
        const float speed = enemy.boss                                                     ? 1.25f
                            : enemy.species == 1 && distance < 5 && enemy.attackTimer <= 0 ? 3.8f
                            : enemy.species == 2                                           ? 2.8f
                            : enemy.fast                                                   ? 2.0f
                                                                                           : 1.45f;
        if (distance > (enemy.boss ? 1.6 : 0.65))
        {
            if (npc)
            {
                const double step = (std::min)(static_cast<double>(speed * dt),
                                               distance - (boss ? 1.6 : 0.65));
                m_World.MoveUnit(enemy, offset.x / distance * step, offset.y / distance * step);
            }
            else
            {
                const Point direction = m_World.FlowDirection(X(), Y());
                const double dx = direction.x * speed * dt;
                const double dy = direction.y * speed * dt;
                if (LevelOne::IsSafe(X(), Y()) || !LevelOne::IsSafe(X() + dx, Y() + dy))
                {
                    m_World.MoveUnit(enemy, dx, dy);
                }
            }
        }
        if (!enemy.boss && std::hypot(X() - target.X(), Y() - target.Y()) < 0.85 &&
            enemy.attackTimer <= 0.0f && m_World.ClearShot(X(), Y(), target.X(), target.Y()))
        {
            damageTarget(enemy.species == 6 ? 18.0f : enemy.fast ? 12.0f : 9.0f);
            if (!npc && enemy.species == 3)
            {
                m_World.m_Story.slowSeconds = 3;
            }
            enemy.attackTimer = 1.0f;
        }
    }

}

void Enemy::Draw(Renderer& r) const
{
    const auto& enemy = *this;

    const Point p = m_World.Project(enemy.X(), enemy.Y());
    const float z = m_World.m_Zoom;
    const float scale = z * (enemy.boss ? 1.75f : 1.0f);
    const auto* target = m_World.m_Scene.Get(m_TargetId);
    const float facing = target && (target->X() - X()) < (target->Y() - Y()) ? -1.0f : 1.0f;
    const float phase =
        m_World.m_Time * (enemy.fast ? 11.0f : 6.0f) + static_cast<float>(enemy.Id() % 97) * 0.37f;
    const double distance =
        std::hypot(enemy.X() - m_World.m_Player->X(), enemy.Y() - m_World.m_Player->Y());
    const bool chasing = target && target->IsVisible() &&
                         std::hypot(target->X() - X(), target->Y() - Y()) >
                             (enemy.boss ? 1.6 : 0.65) &&
                         enemy.windup <= 0.0f;
    const float stride = chasing ? std::sin(phase) * 2.0f : 0.0f;
    const float breathing = std::sin(phase * 0.5f) * 0.6f;
    const float raised = enemy.windup > 0.0f ? (1.0f - enemy.windup) * 15.0f : 0.0f;
    const float variation = static_cast<float>(enemy.Id() % 3) * 0.025f;

    // Local silhouettes use the existing cached triangle/quad meshes. Mirroring
    // and animation affect only draw instances, never the shared geometry.
    auto at = [&](Point local)
    {
        return Point{p.x + local.x * scale * facing, p.y + local.y * scale};
    };
    auto triangle = [&](Point a, Point b, Point c, Color color)
    {
        r.Polygon({at(a), at(b), at(c)}, color);
    };
    auto quad = [&](Point a, Point b, Point c, Point d, Color color)
    {
        r.Polygon({at(a), at(b), at(c), at(d)}, color);
    };
    auto line = [&](Point a, Point b, float width, Color color)
    {
        r.Line(at(a), at(b), width * scale, color);
    };
    auto flesh = [&](Color color)
    {
        if (enemy.hitFlash > 0.0f)
        {
            color.r = color.r * 0.35f + 0.62f;
            color.g = color.g * 0.35f + 0.49f;
            color.b = color.b * 0.35f + 0.37f;
        }
        return color;
    };

    if (!boss && distance < 5)
    {
        const wchar_t* names[] = {L"회색늑대",
                                  L"바위멧돼지",
                                  L"가시등 늑대",
                                  L"덩굴거미",
                                  L"암벽 와이번",
                                  L"붉은비늘 도마뱀",
                                  L"화염 포식자"};
        r.Text(p.x - 36, p.y - 58, names[species], {0.9f, 0.7f, 0.5f});
    }
    ArtDrawRequest model;
    model.asset = boss ? "AshGuardian" : "species:" + std::to_string(species);
    model.origin = p;
    model.zoom = z;
    model.yaw = visualYaw;
    model.instance = Id();
    model.animation = visualAnimation;
    model.opacity = hitFlash > 0 ? 0.65f : 1.0f;
    if (r.DrawArtAsset(model))
    {
        const float width = (boss ? 68.0f : 46.0f) * z;
        const float top = p.y - (boss ? 100.0f : 62.0f) * z;
        r.Rect(p.x - width / 2, top, width, 4 * z, {0.13f, 0.16f, 0.15f});
        r.Rect(p.x - width / 2,
               top,
               width * std::clamp(health / maxHealth, 0.0f, 1.0f),
               4 * z,
               {0.87f, 0.34f, 0.28f});
        return;
    }
    if (species == 4)
    {
        triangle({0, -28}, {-42, -48}, {-26, -8}, {0.38f, 0.24f, 0.29f});
        triangle({0, -28}, {42, -48}, {26, -8}, {0.38f, 0.24f, 0.29f});
    }
    const Color outline = flesh({0.12f, 0.13f, 0.12f});
    const Color bone = flesh({0.78f, 0.72f, 0.53f});
    const Color mouth = {0.13f, 0.045f, 0.035f};
    const Color eye = {1.0f, 0.46f, 0.16f, 1.0f, enemy.windup > 0.0f ? 5.0f : 3.6f};
    const bool spider = species == 3 && !enemy.boss;
    const bool boar = species == 1 && !enemy.boss;
    r.Ellipse(p,
              (spider       ? 34.0f
               : boar       ? 29.0f
               : enemy.fast ? 24.0f
                            : 18.0f) *
                  scale,
              6 * scale,
              {0.035f, 0.06f, 0.045f, 0.40f});

    if (spider)
    {
        const Color shell = flesh({0.20f, 0.25f, 0.16f});
        const Color highlight = flesh({0.35f, 0.42f, 0.22f});
        const Color jointColor = flesh({0.30f, 0.25f, 0.16f});
        auto leg = [&](int index, bool near)
        {
            const float anchors[] = {-12, -4, 4, 11};
            const float knees[] = {-27, -15, 15, 29};
            const float feet[] = {-39, -25, 28, 41};
            const float farY[] = {-29, -38, -36, -26};
            const float nearY[] = {-2, 5, 7, 1};
            const float step =
                chasing ? std::sin(phase + index * 1.7f + (near ? 0 : 3.14159f)) * 2.6f : 0;
            const float lift = chasing ? (std::max)(0.0f, step) : 0;
            const Point root{anchors[index], (near ? -12.0f : -20.0f) + breathing};
            const Point knee{knees[index] + step * 0.5f, near ? nearY[index] : farY[index]};
            const Point ankle{feet[index] + step,
                              (near ? 10.0f + index * 1.4f : -18.0f + index * 2) - lift};
            const Point toe{ankle.x + (index < 2 ? -3.0f : 3.0f), ankle.y + 3};
            line(root, knee, near ? 4.0f : 3.0f, shell);
            line(knee, ankle, 2.7f, near ? jointColor : outline);
            line(ankle, toe, 1.4f, outline);
            r.Ellipse(at(knee), 2.1f * scale, 2.1f * scale, jointColor);
        };
        for (int index = 0; index < 4; ++index)
        {
            leg(index, false);
        }
        r.Ellipse(at({-9, -21 + breathing}), 18 * scale, 12 * scale, outline);
        r.Ellipse(at({-10, -23 + breathing}), 16 * scale, 10 * scale, shell);
        r.Ellipse(at({-13, -25 + breathing}), 10 * scale, 6 * scale, highlight);
        for (int stripe = 0; stripe < 4; ++stripe)
        {
            const float x = -21 + stripe * 6.0f;
            line({x, -28 + breathing}, {x + 5, -20 + breathing}, 1.5f, shell);
        }
        r.Ellipse(at({10, -17}), 12 * scale, 9 * scale, outline);
        r.Ellipse(at({11, -18}), 10 * scale, 7 * scale, shell);
        for (int index = 0; index < 4; ++index)
        {
            leg(index, true);
        }
        r.Ellipse(at({21, -16}), 7 * scale, 5 * scale, shell);
        for (int index = 0; index < 4; ++index)
        {
            r.Ellipse(
                at({19 + index * 2.0f, -18 + (index % 2) * 1.8f}), 1.0f * scale, 1.1f * scale, eye);
        }
        // Paired chelicerae project from the head, without a human jaw or arms.
        quad({23, -13}, {27, -14}, {30, -9}, {26, -8}, jointColor);
        triangle({26, -8}, {30, -9}, {27, -3}, bone);
        quad({21, -12}, {24, -11}, {25, -6}, {21, -7}, jointColor);
        triangle({21, -7}, {25, -6}, {21, -2}, bone);
    }
    else if (boar)
    {
        const Color hide = flesh({0.38f + variation, 0.28f, 0.20f});
        const Color dark = flesh({0.22f, 0.18f, 0.14f});
        const Color flank = flesh({0.52f, 0.38f, 0.26f});
        const Color rock = flesh({0.44f + variation, 0.45f, 0.39f});
        const Color rockShade = flesh({0.30f, 0.32f, 0.28f});
        auto leg = [&](bool front, bool near)
        {
            const float hip = front ? 14.0f : -18.0f;
            const float depth = near ? 2.0f : -3.0f;
            // Opposite diagonal pairs advance together, with a short lifted hoof.
            const float step = stride * (front == near ? 1.0f : -1.0f);
            const float lift = chasing ? (std::max)(0.0f, step) * 0.9f : 0.0f;
            const Color coat = near ? hide : dark;
            quad({hip - 4, -17 + depth},
                 {hip + 4, -17 + depth},
                 {hip + 3 + step, -7 + depth - lift},
                 {hip - 3 + step, -7 + depth - lift},
                 coat);
            quad({hip - 3 + step, -8 + depth - lift},
                 {hip + 3 + step, -8 + depth - lift},
                 {hip + 3 - step, depth - lift},
                 {hip - 3 - step, depth - lift},
                 coat);
            quad({hip - 4 - step, -2 + depth - lift},
                 {hip + 4 - step, -2 + depth - lift},
                 {hip + 5 - step, 2 + depth - lift},
                 {hip - 4 - step, 2 + depth - lift},
                 outline);
            line({hip - step, -1 + depth - lift}, {hip - step, 2 + depth - lift}, 1, rockShade);
        };
        // Far legs, tail and belly sit behind the broad horizontal torso.
        leg(false, false);
        leg(true, false);
        line({-25, -20}, {-35, -22}, 3, dark);
        line({-35, -22}, {-39, -17}, 2.5f, hide);
        line({-39, -17}, {-35, -14}, 2, hide);
        line({-35, -14}, {-32, -17}, 1.5f, dark);
        quad({-27, -25 + breathing},
             {-12, -32 + breathing},
             {14, -33 + breathing},
             {24, -20},
             outline);
        quad({-27, -24 + breathing}, {20, -23 + breathing}, {19, -10}, {-22, -10}, dark);
        quad(
            {-25, -23 + breathing}, {-12, -29 + breathing}, {16, -29 + breathing}, {23, -15}, hide);
        quad({-23, -22}, {8, -25}, {18, -15}, {-18, -12}, flank);
        leg(false, true);
        leg(true, true);
        // A bristled ridge and fitted stone plates preserve the rock-boar identity.
        for (int plate = 0; plate < 5; ++plate)
        {
            const float x = -22 + plate * 7.0f;
            const float top = -28 - (plate > 1 ? 3.0f : 0.0f) + breathing;
            quad({x - 2, top + 3}, {x, top - 4}, {x + 7, top - 2}, {x + 8, top + 6}, rock);
            triangle({x, top - 4}, {x + 4, top - 8}, {x + 7, top - 2}, rockShade);
            line({x + 1, top + 1}, {x + 6, top + 3}, 1, rockShade);
        }
        // The wedge-shaped head projects forward from the shoulders, never upright.
        quad({12, -29}, {24, -27}, {32, -17}, {20, -10}, dark);
        quad({16, -26}, {26, -24}, {35, -16}, {22, -12}, hide);
        triangle({15, -28}, {15, -36}, {24, -29}, dark);
        triangle({20, -27}, {23, -34}, {29, -24}, hide);
        quad({26, -21}, {39, -19}, {42, -10}, {29, -9}, hide);
        quad({37, -19}, {43, -17}, {43, -11}, {38, -10}, dark);
        r.Ellipse(at({40, -15}), 1.3f * scale, 1.7f * scale, mouth);
        r.Ellipse(at({42, -14}), 0.8f * scale, 1.2f * scale, mouth);
        line({28, -11}, {39, -10}, 1.2f, mouth);
        // Both ivory tusks grow from the lower jaw and curve upward.
        quad({33, -12}, {36, -13}, {39, -20}, {36, -18}, bone);
        triangle({36, -18}, {39, -20}, {38, -24}, bone);
        quad({27, -11}, {30, -12}, {33, -20}, {29, -18}, bone);
        triangle({29, -18}, {33, -20}, {31, -25}, bone);
        r.Ellipse(at({24, -23}), 3.0f * scale, 2.2f * scale, outline);
        r.Ellipse(at({25, -23}), 1.8f * scale, 1.4f * scale, eye);
        r.Ellipse(at({25.5f, -23}), 0.65f * scale, 1.2f * scale, mouth);
        line({21, -26}, {28, -25}, 2, dark);
    }
    else if (enemy.fast && !enemy.boss)
    {
        const Color hide = flesh({0.43f + variation, 0.24f, 0.18f});
        const Color mane = flesh({0.23f, 0.16f, 0.14f});
        const Color flank = flesh({0.57f + variation, 0.34f, 0.23f});

        // A low, forward-reaching wolf shape, with a jagged mane and hooked tail.
        quad({-17, -21}, {-31, -29}, {-27, -16}, {-14, -13}, mane);
        triangle({-31, -29}, {-34, -34}, {-29, -19}, outline);
        for (float side : {-1.0f, 1.0f})
        {
            const float hip = side * 13.0f;
            const float step = side * stride;
            quad({hip - 4, -16}, {hip + 3, -15}, {hip + 5 + step, -5}, {hip - 1 + step, -3}, mane);
            quad({hip - 1 + step, -5},
                 {hip + 5 + step, -5},
                 {hip + 7 - step, 1},
                 {hip - 3 - step, 1},
                 hide);
            triangle({hip + 3 - step, -1}, {hip + 9 - step, 2}, {hip + 4 - step, 2}, bone);
        }
        quad({-21, -24 + breathing}, {-7, -30 + breathing}, {15, -25}, {21, -13}, outline);
        quad({-20, -21 + breathing}, {1, -27 + breathing}, {18, -17}, {-13, -10}, hide);
        triangle({-12, -21}, {4, -24}, {12, -13}, flank);
        for (int i = 0; i < 4; ++i)
        {
            const float x = -15.0f + i * 6.0f;
            triangle(
                {x - 4, -24}, {x - 5, -32 - static_cast<float>(i % 2) * 3}, {x + 5, -26}, mane);
        }

        quad({9, -29}, {22, -27}, {28, -17}, {15, -13}, mane);
        triangle({10, -28}, {9, -39}, {18, -30}, outline);
        triangle({18, -28}, {24, -36}, {25, -23}, hide);
        quad({16, -24}, {27, -23}, {34, -17}, {23, -12}, hide);
        quad({20, -17}, {33, -17}, {29, -10}, {19, -12}, mouth);
        triangle({23, -17}, {27, -16}, {25, -9}, bone);
        triangle({29, -16}, {32, -16}, {30, -11}, bone);
        triangle({32, -21}, {36, -18}, {31, -16}, outline);
        triangle({19, -25}, {25, -23}, {20, -21}, eye);
        line({17, -28}, {26, -25}, 2.0f, outline);
        line({-6, -22}, {-2, -16}, 1.4f, bone);
        line({-2, -23}, {2, -17}, 1.2f, bone);
    }
    else
    {
        const Color hide =
            flesh(enemy.boss ? Color{0.27f, 0.25f, 0.27f} : Color{0.32f + variation, 0.38f, 0.23f});
        const Color plate =
            flesh(enemy.boss ? Color{0.43f, 0.37f, 0.35f} : Color{0.44f + variation, 0.47f, 0.29f});
        const Color dark =
            flesh(enemy.boss ? Color{0.17f, 0.16f, 0.19f} : Color{0.23f, 0.27f, 0.16f});

        // Heavy planted feet and long forearms frame the hunched torso.
        for (float side : {-1.0f, 1.0f})
        {
            const float step = side * stride;
            quad({side * 3, -15},
                 {side * 11, -16},
                 {side * 13, -4 + step},
                 {side * 5, -3 + step},
                 dark);
            quad({side * 5, -5 + step},
                 {side * 13, -5 + step},
                 {side * 17, 1 + step},
                 {side * 4, 1 + step},
                 outline);
            for (int claw = 0; claw < 3; ++claw)
            {
                const float x = side * (6.0f + claw * 3.0f);
                triangle({x, -1 + step}, {x + side * 2, -1 + step}, {x + side * 2, 3 + step}, bone);
            }

            const float lift = enemy.boss ? raised : side * stride * 0.6f;
            quad({side * 11, -33},
                 {side * 22, -29 - lift * 0.3f},
                 {side * 26, -12 - lift},
                 {side * 17, -10 - lift},
                 dark);
            quad({side * 20, -19 - lift},
                 {side * 27, -16 - lift},
                 {side * 26, -7 - lift},
                 {side * 17, -10 - lift},
                 hide);
            for (int claw = 0; claw < 3; ++claw)
            {
                const float x = side * (18.0f + claw * 3.0f);
                triangle({x, -10 - lift},
                         {x + side * 2.5f, -9 - lift},
                         {x + side * 3, -2 - lift + claw},
                         bone);
            }

            triangle({side * 10, -31},
                     {side * 18, -46 - (enemy.boss ? 6.0f : 0.0f)},
                     {side * 23, -28},
                     plate);
            triangle({side * 20, -27}, {side * 31, -35}, {side * 26, -19}, dark);
        }

        quad({-15, -35 + breathing}, {12, -38 + breathing}, {17, -18}, {-12, -13}, outline);
        quad({-13, -32 + breathing}, {11, -35 + breathing}, {13, -16}, {-9, -13}, hide);
        triangle({-12, -30}, {0, -34}, {-1, -17}, plate);
        triangle({2, -34}, {13, -30}, {10, -20}, plate);
        line({-6, -22}, {7, -26}, 1.5f, dark);

        if (enemy.boss)
        {
            const Color ember = {
                1.0f, 0.39f, 0.12f, 1.0f, enemy.health < enemy.maxHealth * 0.5f ? 5.0f : 3.5f};
            line({-2, -32}, {2, -27}, 1.2f, ember);
            line({2, -27}, {-3, -22}, 1.2f, ember);
            line({-3, -22}, {1, -16}, 1.0f, ember);
            line({2, -27}, {10, -29}, 0.9f, ember);
        }

        // Angular brow, sunken eye sockets and an open jaw replace the round face.
        quad({-11, -43 + breathing}, {8, -45 + breathing}, {14, -31}, {-8, -28}, dark);
        quad({-9, -40 + breathing}, {8, -42 + breathing}, {11, -31}, {-6, -29}, plate);
        triangle({-10, -38}, {-19, -43}, {-11, -31}, hide);
        triangle({9, -40}, {19, -43}, {13, -32}, hide);
        quad({-7, -32}, {10, -33}, {7, -23}, {-4, -24}, mouth);
        triangle({-6, -32}, {-2, -32}, {-3, -23}, bone);
        triangle({6, -33}, {10, -33}, {7, -24}, bone);
        triangle({0, -25}, {2, -29}, {3, -25}, bone);
        triangle({-8, -39}, {-1, -36}, {-7, -35}, eye);
        triangle({3, -37}, {10, -40}, {9, -35}, eye);
        line({-10, -41}, {-1, -38}, 2.2f, dark);
        line({2, -39}, {11, -43}, 2.2f, dark);

        if (enemy.boss)
        {
            for (float side : {-1.0f, 1.0f})
            {
                quad({side * 7, -43}, {side * 17, -48}, {side * 24, -62}, {side * 12, -53}, bone);
                triangle({side * 17, -48}, {side * 24, -62}, {side * 22, -45}, dark);
                triangle({side * 3, -43}, {side * 5, -55}, {side * 9, -44}, plate);
            }
        }
        else
        {
            triangle({-4, -42}, {-7, -49 - variation * 30}, {0, -44}, dark);
            line({8, -43}, {5, -34}, 1.2f, bone);
        }
    }

    const float width = (enemy.boss   ? 54.0f
                         : spider     ? 78.0f
                         : boar       ? 66.0f
                         : enemy.fast ? 46.0f
                                      : 36.0f) *
                        scale;
    const float top = p.y - (enemy.boss   ? 69.0f
                             : boar       ? 47.0f
                             : enemy.fast ? 44.0f
                                          : 55.0f) *
                                scale;
    r.Rect(p.x - width / 2, top, width, 4 * z, {0.13f, 0.16f, 0.15f});
    r.Rect(p.x - width / 2,
           top,
           width * std::clamp(enemy.health / enemy.maxHealth, 0.0f, 1.0f),
           4 * z,
           {0.87f, 0.34f, 0.28f});
}
