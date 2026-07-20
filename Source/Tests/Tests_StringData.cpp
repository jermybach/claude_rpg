#include "Tests/TestFramework.h"
#include "Core/String/String.h"
#include <initializer_list>
#include "Engine/Data/FormID.h"
#include "Engine/Console/Console.h"

TEST(String_SmallAndHeap)
{
    String s("short");
    CHECK(s.Length() == 5);
    CHECK(s == StringView("short"));

    StringView svTail(" grows well beyond the small buffer capacity");
    s.Append(svTail);
    CHECK(s.Length() == 5 + svTail.Length());
    CHECK(StringView(s.CStr()).StartsWith("short grows"));

    String t = s;
    s.Clear();
    CHECK(t.Length() == 5 + svTail.Length() && s.IsEmpty());

    String u = String::Format("%s=%d", "hp", 100);
    CHECK(u == StringView("hp=100"));
}

TEST(Name_Interning)
{
    Name a(StringView("PistolRusty"));
    Name b(StringView("PistolRusty"));
    Name c(StringView("WaterChip"));
    CHECK(a == b);
    CHECK(a != c);
    CHECK(a.View() == StringView("PistolRusty"));
    CHECK(Name().IsNone());
}

static LoadOrder MakeOrder(std::initializer_list<const char*> files)
{
    TArray<String> arr;
    for (const char* sz : files) arr.Add(String(sz));
    LoadOrder order;
    order.SetFiles(static_cast<TArray<String>&&>(arr));
    return order;
}

TEST(FormID_PackUnpack)
{
    LoadOrder order = MakeOrder({ "Base.json", "DemoMod.json" });

    FormID id = order.Pack("DemoMod.json", 0x4A7);
    CHECK(id.IsValid() && id.Slot() == 1 && id.Local() == 0x4A7);

    CanonicalID canon;
    CHECK(order.Unpack(id, canon));
    CHECK(canon.strFile == StringView("DemoMod.json") && canon.idLocal == 0x4A7);

    CHECK(order.FormatCanonical(id) == StringView("DemoMod.json|0004A7"));
    CHECK(order.ParseCanonical("DemoMod.json|0004A7") == id);
}

TEST(FormID_LoadOrderRemap)
{
    // Same canonical id must survive a reordered load order — the whole point
    // of canonical save serialization (docs/03 §7.1).
    LoadOrder orderA = MakeOrder({ "Base.json", "ModA.json", "ModB.json" });
    LoadOrder orderB = MakeOrder({ "Base.json", "ModB.json", "ModA.json" });

    FormID idA = orderA.ParseCanonical("ModB.json|000010");
    FormID idB = orderB.ParseCanonical("ModB.json|000010");
    CHECK(idA.Slot() == 2 && idB.Slot() == 1);                 // packed differs...
    CHECK(orderA.FormatCanonical(idA) == orderB.FormatCanonical(idB));   // ...canonical identical

    // Missing mod: parse fails validly (caller tombstone-drops, never crashes).
    CHECK(!orderB.ParseCanonical("Removed.json|000001").IsValid());

    // Dynamic (save-slot) ids round-trip without any owning file.
    FormID idDyn = FormID::Make(kSlotSave, 0x77);
    CHECK(orderA.FormatCanonical(idDyn) == StringView("@dyn|000077"));
    CHECK(orderA.ParseCanonical("@dyn|000077") == idDyn);
}

TEST(RefID_Kinds)
{
    RefID placed = RefID::FromPlaced(FormID::Make(0, 0x123));
    RefID dyn = RefID::FromDynamic(42);
    CHECK(!placed.IsDynamic());
    CHECK(dyn.IsDynamic());
    CHECK(placed.IsValid() && dyn.IsValid());
    CHECK(!(placed == dyn));
}

CONVAR_FLOAT(g_cvTestVar, "test_var", 1.5f, kConFlagNone, "test fixture cvar");

TEST(Console_ExecAndRegistry)
{
    CHECK(Console::FindVar("test_var") != nullptr);
    CHECK(Console::FindVar("nonexistent") == nullptr);
    CHECK(g_cvTestVar.GetFloat() == 1.5f);

    Console::Exec("test_var 2.25");
    CHECK(g_cvTestVar.GetFloat() == 2.25f);

    // quoted args + ';' statement separator through the tokenizer
    Console::Exec("test_var \"3.5\"; test_var 4.75");
    CHECK(g_cvTestVar.GetFloat() == 4.75f);

    CHECK(Console::FindCommand("help") != nullptr);
    Console::Exec("unknown_thing 1");    // must not crash, logs warning
}
