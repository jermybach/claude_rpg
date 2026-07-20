#include "Tests/TestFramework.h"
#include "Engine/Data/ModDB.h"
#include "Engine/Console/Console.h"

// Layers the REAL checked-in fixture (Data/Base/Base.json + DemoMod) — this is
// the golden test for docs/03 §7.2 semantics: override, new-in-mod-slot, delete.

TEST(ModDB_FixtureLayering)
{
    ModDB& db = ModDB::Get();
    CHECK(db.LoadAll(SDLRPG_SOURCE_DIR "/Data"));

    // Base 5 + WorldTest 36 + DemoMod (1 override replaces, 1 new, 1 tombstone replaces)
    CHECK(db.RecordCount() == 42);
    CHECK(db.ConflictCount() == 2);
    CHECK(db.Order().FileCount() == 3);

    // Override: last write wins, whole-record replace, DemoMod is the winner
    const Record* pPistol = db.FindByEditorId(Name(StringView("WpnPipePistol")));
    CHECK(pPistol != nullptr);
    CHECK(pPistol->eType == ERecordType::Weapon);
    CHECK(pPistol->payload.Find("name").AsString() == StringView("Polished Pipe Pistol"));
    CHECK(pPistol->payload.Find("damage").AsI64() == 11);
    CHECK(pPistol->payload.Find("meta").Find("modifier").AsString() == StringView("Polished"));
    // packed id belongs to Base's slot (it overrides Base's record, not a new one)
    CHECK(pPistol->id.Slot() == 0);
    CHECK(pPistol->iWinFile == 2);   // DemoMod moved to slot 2 behind WorldTest

    // Untouched base record survives with Base as winner
    const Record* pStim = db.FindByEditorId(Name(StringView("ItmStimpack")));
    CHECK(pStim != nullptr && pStim->iWinFile == 0);
    CHECK(pStim->payload.Find("onUse").Find("heal").AsI64() == 35);

    // New record lives in the mod's slot (2: Base=0, WorldTest=1, DemoMod=2)
    const Record* pCap = db.FindByEditorId(Name(StringView("ItmLuckyCap")));
    CHECK(pCap != nullptr);
    CHECK(pCap->id.Slot() == 2 && pCap->id.Local() == 1);
    CHECK(db.Order().FormatCanonical(pCap->id) == StringView("DemoMod.json|000001"));

    // Tombstone: record hidden from Find, editorId lookup dead
    FormID idCrate = db.Order().ParseCanonical("Base.json|000020");
    CHECK(idCrate.IsValid());
    CHECK(db.Find(idCrate) == nullptr);
    CHECK(db.FindByEditorId(Name(StringView("StcCrateWood"))) == nullptr);

    // Faction record relations parse through payload
    const Record* pFac = db.FindByEditorId(Name(StringView("FacTown")));
    CHECK(pFac != nullptr);
    JsonValue relations = pFac->payload.Find("relations");
    CHECK(relations.Count() == 1);
    CHECK(relations.At(0).Find("disposition").AsI64() == -100);

    // diagnostics command is registered and runs without data loaded twice
    CHECK(Console::FindCommand("data.conflicts") != nullptr);
    Console::Exec("data.conflicts");
}
