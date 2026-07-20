#include "Tests/TestFramework.h"
#include "Core/Containers/TArray.h"
#include "Core/Containers/THashMap.h"
#include "Core/Containers/TLinkedList.h"
#include "Core/Memory/Memory.h"
#include "Core/String/String.h"

TEST(TArray_Basics)
{
    TArray<i32> a;
    CHECK(a.IsEmpty());
    for (i32 i = 0; i < 100; ++i) a.Add(i);
    CHECK(a.Count() == 100);
    CHECK(a[42] == 42);

    a.RemoveAt(0);
    CHECK(a[0] == 1 && a.Count() == 99);
    a.RemoveAtSwap(0);
    CHECK(a.Count() == 98 && a[0] == 99);   // last element swapped in

    a.Insert(0, 777);
    CHECK(a[0] == 777 && a.Count() == 99);
    CHECK(a.Find(777) == 0);
    CHECK(a.Find(-5) == kInvalidIndex32);

    a.Resize(3);
    CHECK(a.Count() == 3);
    a.Clear();
    CHECK(a.IsEmpty());
}

TEST(TArray_NonTrivial)
{
    TArray<String> a;
    for (i32 i = 0; i < 40; ++i) a.Add(String::Format("item_%d_padded_beyond_sso_size", i));
    CHECK(a.Count() == 40);
    CHECK(a[7] == StringView("item_7_padded_beyond_sso_size"));

    TArray<String> b = a;                     // deep copy survives growth reallocs
    a.Clear();
    CHECK(b[39] == StringView("item_39_padded_beyond_sso_size"));

    TArray<String> c = static_cast<TArray<String>&&>(b);
    CHECK(c.Count() == 40 && b.Count() == 0);
}

TEST(THashMap_Churn)
{
    THashMap<u32, u32> map;
    const u32 kN = 10000;
    for (u32 i = 0; i < kN; ++i) map.Insert(i, i * 3);
    CHECK(map.Count() == kN);
    CHECK(*map.Find(1234) == 3702);
    CHECK(map.Find(kN + 1) == nullptr);

    for (u32 i = 0; i < kN; i += 2) CHECK(map.Erase(i));
    CHECK(map.Count() == kN / 2);
    CHECK(map.Find(100) == nullptr);
    CHECK(*map.Find(101) == 303);

    // tombstone slots must be reusable without rehash-thrash
    for (u32 i = 0; i < kN; i += 2) map.Insert(i, i);
    CHECK(map.Count() == kN);
    CHECK(*map.Find(100) == 100);

    u64 cbSum = 0;
    for (auto it = map.Iter(); it; ++it) cbSum += it.Value();
    CHECK(cbSum > 0);
}

TEST(THashMap_StringKeys)
{
    THashMap<String, i32> map;
    map.Insert(String("PistolRusty"), 7);
    map.Insert(String("WaterChip"), 42);
    CHECK(*map.Find(String("WaterChip")) == 42);
    CHECK(map.Find(String("Nope")) == nullptr);
    map[String("WaterChip")] = 43;
    CHECK(*map.Find(String("WaterChip")) == 43);
}

struct TestNode {
    i32 nValue = 0;
    TLink<TestNode> link;
};

TEST(TLinkedList_Intrusive)
{
    using TestList = TLinkedList<TestNode, &TestNode::link>;   // comma-free for the CHECK macro
    TestList list;
    TestNode a, b, c;
    a.nValue = 1; b.nValue = 2; c.nValue = 3;
    list.AddTail(&a);
    list.AddTail(&b);
    list.AddHead(&c);
    CHECK(list.Count() == 3);
    CHECK(list.Head() == &c && list.Tail() == &b);
    CHECK(TestList::Next(&c) == &a);

    list.Remove(&a);
    CHECK(list.Count() == 2);
    CHECK(TestList::Next(&c) == &b);
    list.Remove(&c);
    list.Remove(&b);
    CHECK(list.IsEmpty() && list.Head() == nullptr && list.Tail() == nullptr);
}

TEST(Arena_ScopeReset)
{
    ArenaAllocator arena(4096);
    void* p1 = arena.Alloc(100);
    void* p2 = arena.Alloc(100, 64);
    CHECK(p1 != p2);
    CHECK((reinterpret_cast<usize>(p2) & 63) == 0);
    CHECK(arena.BytesUsed() >= 200);
    arena.Reset();
    CHECK(arena.BytesUsed() == 0);
    CHECK(arena.Alloc(100) == p1);
}
