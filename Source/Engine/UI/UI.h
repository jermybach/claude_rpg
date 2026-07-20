#pragma once
#include "Core/CoreTypes.h"
#include "Core/Math/Math.h"
#include "Core/String/String.h"
#include "Core/Containers/TArray.h"

// Custom retained-mode in-game UI (docs/03 §12). No third-party in-game UI.
// Widget tree, JSON styles, stb_truetype atlas; renders through the normal
// DrawPacket path with scissor rects. ImGui is EDITOR/debug tooling only.
//
// TODO ROADMAP (UI):
//  - [D17] Widget base + Panel/Image/Label/Button/ItemList; focus + hit-test;
//          FontAtlas (stb_truetype, per-size bake); HUD + inventory screens
//  - [D18] dialogue + journal + perk picker screens
//  - [D19] barter screen
//  - [D3]  (early, minimal) console overlay: line edit + log view drawn with
//          debug text until the widget kit lands
//  - [ ]   9-slice panels, controller nav (post-slice)

struct UIRect { f32 x = 0, y = 0, cx = 0, cy = 0; };

enum class EWidgetKind : u8 { Panel, Image, Label, Button, ItemList };

class Widget {
public:
    virtual ~Widget() = default;
    EWidgetKind m_eKind = EWidgetKind::Panel;
    UIRect  m_rect;                 // resolved layout, virtual 1920x1080 space
    bool    m_bVisible = true;
    Widget* m_pParent = nullptr;
    TArray<Widget*> m_children;
    // TODO(D17): style ref, Layout(), Draw(UIDrawList&), OnInput(...)
};

class Screen {
public:
    virtual ~Screen() = default;
    virtual void Refresh() = 0;     // explicit data-binding — no reactive framework
    Widget* m_pRoot = nullptr;
};

class UISystem {
public:
    // TODO(D17): screen stack push/pop, per-frame layout+draw, input routing
    TArray<Screen*> m_screenStack;
};
