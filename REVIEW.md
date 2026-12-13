# Blowfish — ghid de review (v0)

Acest document e pentru un review complet al implementării curente: ce
există, ce garantează, ce lipsește și unde sunt riscurile. Specificația
completă rămâne [`SPEC.md`](./SPEC.md); starea pe felii este în
[`STATUS.md`](./STATUS.md).

## Ce se poate rula acum

```sh
make                 # blow + blow-runner
make test            # 71 verificări aurii
make test-asan       # aceleași teste cu ASan + UBSan + LeakSanitizer

./blow run tests/lang/07-class.x
./blow build tests/neb/01-roundtrip.x /tmp/a.neb
./blow run /tmp/a.neb
./blow-runner run /tmp/a.neb
```

Toate comenzile rulează pe hostul de test prin `scripts/sync.sh`; nimic nu se
compilează local.

## Pipeline

```
sursă .x
  → lexer
  → parser (AST în arenă, noduri indexate)
  → verificator (nume, tipuri, interfețe, mutabilitate, exhaustivitate)
  → lowering (bytecode + inlining)
  → Convolutions (fold, propagare, DCE, jump threading)
  → Program
      ├── direct în VM (blow run sursă)
      └── serializează .neb → loader → VM (blow run / blow-runner)
```

## Harta modulelor

| Folder | Rol |
|---|---|
| `src/lexer` | tokeni, scanner, keywords, numere, string-uri, `native c` |
| `src/ast` | arenă de noduri, payload-uri, dump |
| `src/parser` | recursive descent, împărțit pe zone gramaticale |
| `src/verify` | scope, tipuri, inferență, interfețe, mutabilitate, `match` |
| `src/value` | valorile runtime: nil, bool, int, float, string, list, map, enum |
| `src/bytecode` | opcode-uri, chunks, pool de constante, `.neb` |
| `src/lower` | AST → bytecode, inclusiv inlining |
| `src/opt` | Convolutions: filtre pe bytecode |
| `src/vm` | execuție, frame-uri, colecții, clase, enum-uri, GC |
| `src/cli` | `lex`, `parse`, `check`, `run`, `build` |
| `include/blow.h` | suprafața C publică (schiță) |

## Invariante

- **C11, zero dependențe**; build curat cu `-Wall -Wextra -Werror`.
- **Niciun fișier sursă peste 200 de linii**; maximul curent este 199.
- **AST imutabil după parsare**; nodurile se referă prin `NodeId`.
- **Bytecode determinist**: ordine fixă, little-endian, fără padding.
- **Fără alocări ascunse în VM**: tot heap-ul trece prin `vm_alloc`.
- **GC doar la puncte sigure**, între instrucțiuni; niciodată în `vm_alloc`.
- **Ordinea de evaluare** este stânga-dreapta, sus-jos.

## Model de valori și memorie

- Valori: `nil`, `bool`, întregi 64-bit, `float` 64-bit, string imutabil,
  listă, map cu ordinea inserției, enum cu payload.
- Clasele sunt reprezentate ca map-uri cu marcaj ascuns `__class`; metodele
  se rezolvă la runtime după `(clasă, nume)`.
- GC mark-and-sweep pe host: rădăcini = globale + stivă; prag 1024, apoi
  `2 × live`. `BLOW_GC_TRACE=1` arată ciclurile.
- Nu există încă Gills (heap-uri separate, granturi, pointeri).

## Bytecode

- Mașină pe stivă, operanzi pe 32 de biți, un chunk per funcție/metodă.
- Opcode-uri pentru aritmetică, control, colecții, apeluri, clase, enum-uri.
- `OP_INVOKE` face dispatch după numele metodei pe instanță; fără vtable.
- `OP_NEW` construiește instanța dintr-un map cu câmpuri în ordinea declarației.

## Verificare

- nume, aritate, duplicate, condiții `bool`;
- tipuri declarate + inferență (binding-uri, câmpuri, metode, retururi, fixpoint);
- interfețe nominale cu verificare structurală a metodelor;
- `match` exhaustiv pe enum-uri;
- mutabilitate `val`/`const`, câmpuri și metode mutatoare pe receptori `val`;
- `self` tipat în corpul metodelor.

Coduri folosite: `E0201`–`E0218`, `E0400`, plus cele de lexer/parser.

## Optimizări (Convolutions)

| Filter | Ce face |
|---|---|
| constant folding | pliază `CONST CONST OP` și `CONST NEG/NOT` |
| propagare | `GET_LOCAL/GLOBAL` → `CONST` în bloc de bază, cu invalidare |
| DCE | cod după `jump`/`return`/`halt`, ramuri constante, `push`+`pop` |
| jump threading | sare direct la destinația finală a lanțurilor de `jump` |

Inlining-ul se face la lowering, nu ca filter: funcții cu corp-expresie sau
bloc ≤ 8 instrucțiuni, plus metode apelate prin `self`.

## Testare

- 71 de verificări aurii: lexer, parser, parser errors, verify, verify errors,
  programe executabile, inlining, optimizări, `.neb` roundtrip + determinism,
  runner.
- `make test-asan` rulează integral cu ASan + UBSan + LeakSanitizer; trecut
  curat la ultima verificare.
- Runner-ul este testat separat: acceptă `.neb`, refuză sursa `.x`.

## Abateri conștiente de la SPEC (v0)

1. **Clasele au semantică de referință**, nu de val. SPEC cere copiere la
   atribuire; v0 folosește map-uri partajate.
2. **Enum-urile cu bază sunt `V_ENUM`**, nu întregi bruți; lipsește `as u8`
   și layout-ul C.
3. **Fără fire/task-uri/pointeri/native**; `spawn`, `thread`, `raw`, `ref`,
   `ptr`, `extern` nu au încă execuție.
4. **Fără Gills**: un singur heap pe VM, fără granturi sau regiuni.
5. **Interfețele sunt nominale la atribuire**, dar dispatch-ul e după nume la
   runtime; fără vtable.
6. **`.neb` v1** folosește FNV-1a 32-bit, nu BLAKE2s; fără semnătură, fără
   tabelă de span-uri.
7. **Inlining-ul are limite de buget** (4 niveluri, 64 apeluri, corp ≤ 8
   instrucțiuni) și nu acoperă metode pe alți receptori.
8. **GC-ul este stop-the-world pe host**; fără bariere de scriere, weak refs
   sau finalizatori.
9. **Map-urile sunt listă de intrări**, nu hash map; `O(n)` la căutare.
10. **CLI-ul** este `blow ...`, nu `cube ...`; cubes și manifestele sunt
    încă doar în documentație.

## Riscuri și datorii tehnice

- Modelul de obiecte (map + marcaj ascuns) e convenabil, dar nu oferă încă
  semantică de val; o schimbare aici atinge VM-ul, `OP_NEW`, `OP_FIELD_*` și GC.
- Inlining-ul la lowering crește numărul de sloturi locale; nu există
  reutilizare sau limită de dimensiune pe chunk.
- Analiza de mutații e structurală și conservatoare; poate rata mutații prin
  containere sau prin metode apelate indirect.
- Fără hash map, programele cu map-uri mari vor fi lente.
- `.neb` nu are încă versionare pe feature-uri sau verificare de integritate
  criptografică.
- Nu există încă un runner cross-compilat sau un profil MCU real.

## Pași mari rămași

1. **Gills**: arene, granturi, pointeri cu generație, `slice`, `raw`.
2. **Task-uri și fire**: `spawn`/`await`, `thread`, canale, `Shared`/`atom`.
3. **Model de obiecte cu semantică de val** pentru clase.
4. **`native c` + `extern`** și profilul runner fără libc.
5. **Cubes**: manifest, dependențe, capabilități, `cube build/audit/size`.
6. **Embedding API** real (`blow.h`), limite de execuție și erori JSON.
7. **Hash map** și optimizări de colecții.
8. **Span-uri în `.neb`** pentru diagnostice la runtime.

## Unde să te uiți la review

- `src/vm/vm_run.c` — bucla de execuție și contractul stivei.
- `src/lower/lower_inline*.c` — inlining și contextul de `return`.
- `src/opt/` — scanare, rebuild, fold, DCE, threading.
- `src/verify/verify_iface.c`, `verify_mut.c`, `verify_ret*.c` — regulile
  semantice netriviale.
- `tests/` — fiecare felie are exemplu și expected.
