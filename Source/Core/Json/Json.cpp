#include "Core/Json/Json.h"
#include "Core/Platform/FileSystem.h"
#include "Core/Debug/Assert.h"
#include "Core/Json/yyjson/yyjson.h"
#include <cstdlib>

static yyjson_val* V(const JsonValue& v) { return static_cast<yyjson_val*>(v.Raw()); }

bool JsonValue::IsNull() const   { return yyjson_is_null(V(*this)); }
bool JsonValue::IsObject() const { return yyjson_is_obj(V(*this)); }
bool JsonValue::IsArray() const  { return yyjson_is_arr(V(*this)); }
bool JsonValue::IsString() const { return yyjson_is_str(V(*this)); }
bool JsonValue::IsNumber() const { return yyjson_is_num(V(*this)); }
bool JsonValue::IsBool() const   { return yyjson_is_bool(V(*this)); }

StringView JsonValue::AsString(StringView svDefault) const
{
    if (!yyjson_is_str(V(*this))) return svDefault;
    return StringView(yyjson_get_str(V(*this)), u32(yyjson_get_len(V(*this))));
}

f64 JsonValue::AsF64(f64 fDefault) const
{
    yyjson_val* p = V(*this);
    if (yyjson_is_real(p)) return yyjson_get_real(p);
    if (yyjson_is_int(p)) return f64(yyjson_get_sint(p));
    return fDefault;
}

i64 JsonValue::AsI64(i64 nDefault) const
{
    yyjson_val* p = V(*this);
    if (yyjson_is_int(p)) return yyjson_get_sint(p);
    if (yyjson_is_real(p)) return i64(yyjson_get_real(p));
    return nDefault;
}

u32 JsonValue::AsU32(u32 nDefault) const
{
    i64 n = AsI64(i64(nDefault));
    return (n < 0 || n > i64(0xFFFFFFFFll)) ? nDefault : u32(n);
}

bool JsonValue::AsBool(bool bDefault) const
{
    return yyjson_is_bool(V(*this)) ? yyjson_get_bool(V(*this)) : bDefault;
}

u32 JsonValue::Count() const { return u32(yyjson_arr_size(V(*this))); }

JsonValue JsonValue::At(u32 i) const { return JsonValue(yyjson_arr_get(V(*this), i)); }

JsonValue JsonValue::Find(StringView svKey) const
{
    return JsonValue(yyjson_obj_getn(V(*this), svKey.Data(), svKey.Length()));
}

JsonObjectIter::JsonObjectIter(JsonValue obj)
{
    static_assert(sizeof(yyjson_obj_iter) <= sizeof(m_storage), "grow JsonObjectIter::m_storage");
    m_bValid = yyjson_obj_iter_init(V(obj), reinterpret_cast<yyjson_obj_iter*>(m_storage));
}

bool JsonObjectIter::Next(JsonMember& out)
{
    if (!m_bValid) return false;
    auto* pIter = reinterpret_cast<yyjson_obj_iter*>(m_storage);
    yyjson_val* pKey = yyjson_obj_iter_next(pIter);
    if (!pKey) return false;
    out.key = StringView(yyjson_get_str(pKey), u32(yyjson_get_len(pKey)));
    out.value = JsonValue(yyjson_obj_iter_get_val(pKey));
    return true;
}

JsonDoc::~JsonDoc() { Release(); }

JsonDoc& JsonDoc::operator=(JsonDoc&& rhs) noexcept
{
    if (this != &rhs) {
        Release();
        m_pDoc = rhs.m_pDoc;
        rhs.m_pDoc = nullptr;
    }
    return *this;
}

void JsonDoc::Release()
{
    if (m_pDoc) { yyjson_doc_free(static_cast<yyjson_doc*>(m_pDoc)); m_pDoc = nullptr; }
}

bool JsonDoc::Parse(StringView svText, String* pOutError)
{
    Release();
    yyjson_read_err err;
    m_pDoc = yyjson_read_opts(const_cast<char*>(svText.Data()), svText.Length(),
                              YYJSON_READ_NOFLAG, nullptr, &err);
    if (!m_pDoc && pOutError)
        *pOutError = String::Format("%s (at byte %llu)", err.msg, u64(err.pos));
    return m_pDoc != nullptr;
}

bool JsonDoc::ParseFile(StringView svPath, String* pOutError)
{
    String strText;
    if (!FileSys::ReadAllText(svPath, strText)) {
        if (pOutError) *pOutError = String::Format("cannot read file");
        return false;
    }
    return Parse(strText.View(), pOutError);
}

JsonValue JsonDoc::Root() const
{
    return JsonValue(m_pDoc ? yyjson_doc_get_root(static_cast<yyjson_doc*>(m_pDoc)) : nullptr);
}

// ---- JsonWriter ------------------------------------------------------------

static yyjson_mut_doc* D(void* p) { return static_cast<yyjson_mut_doc*>(p); }

JsonWriter::JsonWriter() { m_pDoc = yyjson_mut_doc_new(nullptr); }
JsonWriter::~JsonWriter() { yyjson_mut_doc_free(D(m_pDoc)); }

void JsonWriter::Attach(void* pVal)
{
    auto* pV = static_cast<yyjson_mut_val*>(pVal);
    if (m_cStack == 0) {
        FATAL_ASSERT(m_pPendingKey == nullptr, "Key() before root container");
        yyjson_mut_doc_set_root(D(m_pDoc), pV);
        return;
    }
    auto* pTop = static_cast<yyjson_mut_val*>(m_apStack[m_cStack - 1]);
    if (yyjson_mut_is_obj(pTop)) {
        FATAL_ASSERT(m_pPendingKey != nullptr, "object member value without Key()");
        yyjson_mut_obj_add(pTop, static_cast<yyjson_mut_val*>(m_pPendingKey), pV);
        m_pPendingKey = nullptr;
    } else {
        FATAL_ASSERT(m_pPendingKey == nullptr, "Key() inside array");
        yyjson_mut_arr_append(pTop, pV);
    }
}

void JsonWriter::BeginObject()
{
    yyjson_mut_val* p = yyjson_mut_obj(D(m_pDoc));
    Attach(p);
    FATAL_ASSERT(m_cStack < 32, "JsonWriter nesting too deep");
    m_apStack[m_cStack++] = p;
}

void JsonWriter::BeginArray()
{
    yyjson_mut_val* p = yyjson_mut_arr(D(m_pDoc));
    Attach(p);
    FATAL_ASSERT(m_cStack < 32, "JsonWriter nesting too deep");
    m_apStack[m_cStack++] = p;
}

void JsonWriter::EndObject()
{
    FATAL_ASSERT(m_cStack > 0 && yyjson_mut_is_obj(static_cast<yyjson_mut_val*>(m_apStack[m_cStack - 1])));
    --m_cStack;
}

void JsonWriter::EndArray()
{
    FATAL_ASSERT(m_cStack > 0 && yyjson_mut_is_arr(static_cast<yyjson_mut_val*>(m_apStack[m_cStack - 1])));
    --m_cStack;
}

void JsonWriter::Key(StringView svKey)
{
    FATAL_ASSERT(m_pPendingKey == nullptr, "two Key() calls in a row");
    m_pPendingKey = yyjson_mut_strncpy(D(m_pDoc), svKey.Data(), svKey.Length());
}

void JsonWriter::Value(StringView sv) { Attach(yyjson_mut_strncpy(D(m_pDoc), sv.Data(), sv.Length())); }
void JsonWriter::Value(f64 f)         { Attach(yyjson_mut_real(D(m_pDoc), f)); }
void JsonWriter::Value(i64 n)         { Attach(yyjson_mut_sint(D(m_pDoc), n)); }
void JsonWriter::Value(bool b)        { Attach(yyjson_mut_bool(D(m_pDoc), b)); }
void JsonWriter::ValueNull()          { Attach(yyjson_mut_null(D(m_pDoc))); }

String JsonWriter::ToString(bool bPretty) const
{
    FATAL_ASSERT(m_cStack == 0, "ToString() with %u unclosed containers", m_cStack);
    yyjson_write_flag flags = bPretty ? YYJSON_WRITE_PRETTY_TWO_SPACES : YYJSON_WRITE_NOFLAG;
    usize cb = 0;
    char* psz = yyjson_mut_write(D(m_pDoc), flags, &cb);
    if (!psz) return String();
    String str(StringView(psz, u32(cb)));
    free(psz);   // yyjson default allocator is libc malloc
    return str;
}
