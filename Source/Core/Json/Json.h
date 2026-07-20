#pragma once
#include "Core/CoreTypes.h"
#include "Core/String/String.h"

// Engine JSON API over vendored yyjson 0.10.0 (MIT, Source/Core/Json/yyjson/).
// yyjson types never leave this module (docs/05 §3): values are opaque views
// that stay valid for the lifetime of their owning JsonDoc. C library — no
// exceptions, plays clean with /EHs-c-.
//
// TODO ROADMAP (Json):
//  - [D7]  in use by ModDB record layering                       (done)
//  - [D12] JsonWriter drives split save files                    (writer ready)
//  - [ ]   PROP-reflection marshal JSON <-> typed structs
//  - [ ]   SAX-style streaming read if save files ever get big enough to matter

class JsonValue {
public:
    JsonValue() = default;
    explicit JsonValue(void* pVal) : m_pVal(pVal) {}

    bool IsValid() const  { return m_pVal != nullptr; }
    bool IsNull() const;
    bool IsObject() const;
    bool IsArray() const;
    bool IsString() const;
    bool IsNumber() const;
    bool IsBool() const;

    // Readers return the default on type mismatch — data errors never assert (docs/05 §4).
    StringView AsString(StringView svDefault = StringView("")) const;
    f64  AsF64(f64 fDefault = 0.0) const;
    i64  AsI64(i64 nDefault = 0) const;
    u32  AsU32(u32 nDefault = 0) const;
    bool AsBool(bool bDefault = false) const;

    u32       Count() const;                  // array length (0 if not an array)
    JsonValue At(u32 i) const;                // array element
    JsonValue Find(StringView svKey) const;   // object member; invalid if absent
    bool      Has(StringView svKey) const { return Find(svKey).IsValid(); }

    void* Raw() const { return m_pVal; }

private:
    void* m_pVal = nullptr;    // yyjson_val*
};

struct JsonMember {
    StringView key;
    JsonValue  value;
};

// Sequential object iteration:
//   JsonObjectIter it(obj); JsonMember m; while (it.Next(m)) { ... }
class JsonObjectIter {
public:
    explicit JsonObjectIter(JsonValue obj);
    bool Next(JsonMember& out);

private:
    alignas(8) u8 m_storage[48];   // opaque yyjson_obj_iter (size checked in Json.cpp)
    bool m_bValid = false;
};

class JsonDoc {
public:
    JsonDoc() = default;
    ~JsonDoc();
    SDLRPG_NO_COPY(JsonDoc);
    JsonDoc(JsonDoc&& rhs) noexcept : m_pDoc(rhs.m_pDoc) { rhs.m_pDoc = nullptr; }
    JsonDoc& operator=(JsonDoc&& rhs) noexcept;

    bool Parse(StringView svText, String* pOutError = nullptr);
    bool ParseFile(StringView svPath, String* pOutError = nullptr);
    JsonValue Root() const;
    bool IsValid() const { return m_pDoc != nullptr; }

private:
    void Release();
    void* m_pDoc = nullptr;    // yyjson_doc*
};

// Stack-based JSON builder for saves/configs. Usage:
//   JsonWriter w;
//   w.BeginObject();
//     w.KV("name", "MySave01"); w.Key("refs"); w.BeginArray(); ... w.EndArray();
//   w.EndObject();
//   String strText = w.ToString();
class JsonWriter {
public:
    JsonWriter();
    ~JsonWriter();
    SDLRPG_NO_COPY(JsonWriter);

    void BeginObject();
    void EndObject();
    void BeginArray();
    void EndArray();

    void Key(StringView svKey);              // next value attaches under this key
    void Value(StringView sv);
    void Value(const char* sz) { Value(StringView(sz)); }
    void Value(f64 f);
    void Value(i64 n);
    void Value(u32 n) { Value(i64(n)); }
    void Value(bool b);
    void ValueNull();

    void KV(StringView svKey, StringView sv)  { Key(svKey); Value(sv); }
    void KV(StringView svKey, const char* sz) { Key(svKey); Value(sz); }
    void KV(StringView svKey, f64 f)          { Key(svKey); Value(f); }
    void KV(StringView svKey, i64 n)          { Key(svKey); Value(n); }
    void KV(StringView svKey, u32 n)          { Key(svKey); Value(n); }
    void KV(StringView svKey, bool b)         { Key(svKey); Value(b); }

    String ToString(bool bPretty = true) const;

private:
    void Attach(void* pVal);
    void* m_pDoc = nullptr;        // yyjson_mut_doc*
    void* m_apStack[32];           // container nesting (yyjson_mut_val*)
    u32   m_cStack = 0;
    void* m_pPendingKey = nullptr; // yyjson_mut_val* string awaiting its value
};
