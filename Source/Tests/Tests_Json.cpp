#include "Tests/TestFramework.h"
#include "Core/Json/Json.h"

TEST(Json_ParseBasics)
{
    JsonDoc doc;
    CHECK(doc.Parse(R"({"name":"Pipe Pistol","damage":8,"fRate":2.5,"bHitscan":true,"tags":["gun","junk"],"nested":{"x":1},"none":null})"));
    JsonValue root = doc.Root();
    CHECK(root.IsObject());

    CHECK(root.Find("name").AsString() == StringView("Pipe Pistol"));
    CHECK(root.Find("damage").AsI64() == 8);
    CHECK(root.Find("damage").AsU32() == 8u);
    CHECK(root.Find("fRate").AsF64() == 2.5);
    CHECK(root.Find("bHitscan").AsBool());
    CHECK(root.Find("none").IsNull());
    CHECK(!root.Find("absent").IsValid());
    CHECK(root.Has("nested") && root.Find("nested").Find("x").AsI64() == 1);

    JsonValue tags = root.Find("tags");
    CHECK(tags.IsArray() && tags.Count() == 2);
    CHECK(tags.At(1).AsString() == StringView("junk"));

    // type-mismatch reads fall back to defaults, never assert (docs/05 §4)
    CHECK(root.Find("name").AsI64(-1) == -1);
    CHECK(root.Find("damage").AsString("dflt") == StringView("dflt"));

    u32 cMembers = 0;
    JsonObjectIter it(root);
    JsonMember m;
    while (it.Next(m)) ++cMembers;
    CHECK(cMembers == 7);
}

TEST(Json_MalformedRejected)
{
    JsonDoc doc;
    String strError;
    CHECK(!doc.Parse(R"({"broken": )", &strError));
    CHECK(!strError.IsEmpty());
    CHECK(!doc.Root().IsValid());

    CHECK(!doc.Parse("", &strError));
    CHECK(!JsonDoc().Root().IsValid());
}

TEST(Json_WriterRoundTrip)
{
    JsonWriter w;
    w.BeginObject();
      w.KV("file", "Save01");
      w.KV("version", i64(3));
      w.KV("playtime", 12.5);
      w.KV("bHardcore", false);
      w.Key("refs");
      w.BeginArray();
        w.BeginObject();
          w.KV("ref", "Base.json|0004A7");
          w.KV("deleted", true);
        w.EndObject();
        w.Value(i64(42));
        w.ValueNull();
      w.EndArray();
    w.EndObject();

    String strCompact = w.ToString(false);
    CHECK(!strCompact.IsEmpty());

    JsonDoc doc;
    CHECK(doc.Parse(strCompact.View()));
    JsonValue root = doc.Root();
    CHECK(root.Find("file").AsString() == StringView("Save01"));
    CHECK(root.Find("version").AsI64() == 3);
    CHECK(root.Find("playtime").AsF64() == 12.5);
    CHECK(!root.Find("bHardcore").AsBool(true));
    JsonValue refs = root.Find("refs");
    CHECK(refs.Count() == 3);
    CHECK(refs.At(0).Find("deleted").AsBool());
    CHECK(refs.At(1).AsI64() == 42);
    CHECK(refs.At(2).IsNull());

    // pretty output parses identically
    JsonDoc doc2;
    CHECK(doc2.Parse(w.ToString(true).View()));
    CHECK(doc2.Root().Find("version").AsI64() == 3);
}
