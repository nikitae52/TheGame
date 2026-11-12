"""Apply the two explicitly authorized C++ encounter integration changes."""
from pathlib import Path
import json

content = Path(__file__).resolve().parents[3]
assert content.name == 'Content' and content.parent.name == 'FriendGame'
project = content.parent
header = project / 'Source/TheGame/Public/JRPGPrototype.h'
unit = project / 'Source/TheGame/Private/TGUnit.cpp'
patches = []

header_bytes = header.read_bytes()
newline = b'\r\n' if b'\r\n' in header_bytes else b'\n'
old_header = b'    bool IsDefeated(FName Id) const { return DefeatedEncounters.Contains(Id); }'
new_header = b'    UFUNCTION(BlueprintPure, Category="Prototype")' + newline + old_header
assert header_bytes.count(old_header) == 1
assert new_header not in header_bytes, 'IsDefeated is already exposed; review before applying'
patches.append((header, header_bytes, header_bytes.replace(old_header, new_header, 1)))

unit_bytes = unit.read_bytes()
unit_newline = b'\r\n' if b'\r\n' in unit_bytes else b'\n'
include = b'#include "TGUnit.h"'
assert unit_bytes.count(include) == 1
assert b'#include "JRPGPrototype.h"' not in unit_bytes
new_unit = unit_bytes.replace(include, include + unit_newline + b'#include "JRPGPrototype.h"', 1)
old_block = '''\t\t\t\tif (PlayerAlive == 0 && GEngine) 
\t\t\t\t\tGEngine->AddOnScreenDebugMessage(-1, 100.0f, FColor::Red, TEXT("ГРА ЗАКІНЧЕНА! Всі ваші юніти загинули."));
\t\t\t\telse if (EnemyAlive == 0 && GEngine) 
\t\t\t\t\tGEngine->AddOnScreenDebugMessage(-1, 100.0f, FColor::Green, TEXT("ПЕРЕМОГА! Всі вороги знищені."));'''
new_block = '''\t\t\t\tif (PlayerAlive == 0)
\t\t\t\t{
\t\t\t\t\tif (GEngine)
\t\t\t\t\t{
\t\t\t\t\t\tGEngine->AddOnScreenDebugMessage(-1, 100.0f, FColor::Red, TEXT("ГРА ЗАКІНЧЕНА! Всі ваші юніти загинули."));
\t\t\t\t\t}
\t\t\t\t}
\t\t\t\telse if (EnemyAlive == 0)
\t\t\t\t{
\t\t\t\t\tif (GEngine)
\t\t\t\t\t{
\t\t\t\t\t\tGEngine->AddOnScreenDebugMessage(-1, 100.0f, FColor::Green, TEXT("ПЕРЕМОГА! Всі вороги знищені."));
\t\t\t\t\t}

\t\t\t\t\tif (auto* GI = GetGameInstance<UJRPGPrototypeGameInstance>())
\t\t\t\t\t{
\t\t\t\t\t\tGI->AutoVictory();
\t\t\t\t\t}
\t\t\t\t}'''
old_block = old_block.replace('\n', unit_newline.decode()).encode('utf-8')
new_block = new_block.replace('\n', unit_newline.decode()).encode('utf-8')
assert new_unit.count(old_block) == 1, 'The victory block changed; inspect before applying'
new_unit = new_unit.replace(old_block, new_block, 1)
patches.append((unit, unit_bytes, new_unit))

# Validate every replacement before writing either source file.
backup_dir = content / 'Developers/Codex/EncounterSetup/CppBeforeBattleIntegration'
backup_dir.mkdir(parents=True, exist_ok=True)
for path, before, after in patches:
    backup = backup_dir / (path.name + '.bak')
    if not backup.exists(): backup.write_bytes(before)
    path.write_bytes(after)
print(json.dumps({'updated': [str(p.relative_to(project)) for p, _, _ in patches]}, ensure_ascii=False))
