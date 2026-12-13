# Blowfish — stare

Actualizat: 2026-12-13.

Toate verificările rulează pe hostul de test, prin `scripts/sync.sh`. Nimic nu
se compilează pe mașina locală.

## Felii livrate

| Felie | Conținut |
|---|---|
| 1 | lexer, tokeni, harness |
| 2a | AST cu arenă, diagnostic, parser de bază |
| 2b | clase, enum, interfețe, `match`, bucle, `try` |
| 2c | `extern func` și `native c` în AST |
| 3 | verificator: nume, aritate, duplicate, tipuri |
| 4 | bytecode, lowering, VM: aritmetică, control, funcții, colecții, metode |
| 5 | clase: constructori, câmpuri, metode, `self`, metode asociate |
| 6 | enum-uri (ambele forme) și execuția `match` |
| 7 | GC mark-and-sweep pe host |
| 8 | `.neb`: build, loader, checksum, determinism |
| 9 | profil runner: VM + loader, fără lexer/parser |
| 10 | interfețe, inferență de tip, verificare de membri |
| 11 | Convolutions: constant folding |
| 12 | propagarea tipurilor inferite în symbol table |
| 13 | Convolutions: dead code elimination |
| 14 | tipul payload-ului în pattern-uri |
| 15 | Convolutions: jump threading |
| 16 | Convolutions: propagarea constantelor |
| 17 | tipul lui `self` în metode |
| 18 | inferența tipului de retur |
| 19 | inferența returului pentru metode |
| 20 | inlining pentru funcții cu corp-expresie |
| 21 | fixpoint la inferența returului |
| 22 | verificarea mutabilității binding-urilor |
| 23 | inlining pentru funcții cu corp-bloc |
| 24 | mutabilitatea câmpurilor pe receptori `val` |
| 25 | inlining pentru metode prin `self` |
| 26 | hardening: ASan/UBSan + docs de review |

**Total: 71 verificări verzi, build curat cu `-Werror`.**

| Suită | Verificări |
|---|---|
| lexer | 4 |
| parser + parser errors | 9 |
| verify + verify errors | 18 |
| programe `tests/lang` | 15 |
| inlining | 9 |
| optimizări | 12 |
| `.neb` + runner | 4 |

## Structura `src/`

| Folder | Rol |
|---|---|
| `src/cli/` | comenzi: `lex`, `parse`, `check`, `run`, `build`, plus utilitare |
| `src/lexer/` | tokeni, scanner, keywords, numere, string-uri, `native c` |
| `src/ast/` | arenă, payload-uri, dump pe categorii |
| `src/diag/` | diagnostice |
| `src/parser/` | recursive descent, împărțit pe zone gramaticale |
| `src/verify/` | verificator, împărțit pe roluri |
| `src/value/` | valorile runtime: nil, bool, int, float, string, liste, map-uri |
| `src/bytecode/` | opcode-uri, chunks, constant pool, format `.neb` |
| `src/lower/` | AST → bytecode |
| `src/opt/` | Convolutions: filtre pe bytecode |
| `src/vm/` | execuție pe stivă, frame-uri, apeluri |
| `src/main.c` | dispatch |

Regulă: niciun fișier peste 200 de linii. Cel mai mare are 199.

Review complet: [`REVIEW.md`](./REVIEW.md) — pipeline, invariante, abateri
conștiente de la SPEC, riscuri și pași mari rămași.

Folderele pentru pașii următori (`verify`, `lower`, `bytecode`, `vm`, `gills`,
`task`, `reactor`, `gc`) sunt rezervate în README.

## Ce parsează parserul acum

- `use` cu `::` și alias;
- `val` / `var` / `const`, `func` cu corp-bloc sau corp-expresie;
- `class` cu atribute `@repr(C)`, `@device`, `@volatile`, `@endian(big|little)`,
  câmpuri, metode și `from` interfețe;
- `interface` cu semnături;
- `enum` în ambele forme (întreg cu bază și tagged union);
- `match` cu pattern-uri wildcard, literal, identificator și variantă cu
  sub-pattern-uri;
- `if` / `else if` / `else`, `while`, `for … in`, `repeat … until`,
  `wait until`;
- `try` / `catch`, `throw` (ca expresie), `return`, `break`, `continue`;
- `extern func` cu parametri și tip de retur, și blocuri `native c { }`.
- expresii: literali, unare, binare cu precedență, `as`, apeluri cu argumente
  numite, acces la câmp, indexare, liste, map-uri, intervale.

## Ce încă nu parsează

- lambda `func(x) = …` în expresie;
- `spawn` / `thread` ca declarații (ca operatori unari funcționează).

## Ce verifică `blow check`

- nume definite: variabile, funcții, clase, enum-uri, interfețe, builtin-uri;
- aritate la apelurile de funcții cunoscute;
- declarații duplicate în același scope;
- tipuri: primitive, clase, enum-uri, interfețe; altfel `E0217`;
- `self` este disponibil în corpul funcțiilor.

## Ce rulează `blow run`

- valori `nil`, `bool`, întregi, `float`, `string`, liste, map-uri;
- variabile globale și locale, atribuiri simple și compuse;
- aritmetică întreagă și float, comparații, `!`, `-`;
- concatenare de string-uri;
- `if` / `else`, `while`, `for x in a..b`, `a..=b`, `for x in listă` și `for k, v in map`;
- indexare și scriere `xs[i]`, `m[k] = v`;
- `len(...)` pentru liste, string-uri și map-uri;
- metode: `push`, `pop`, `len`, `has`, `delete`, `keys`, `values`, `clear`;
- clase: constructori cu argumente numite `Point(x: 1, y: 2)`, câmpuri
  citite/scrise cu `p.x`, metode cu `self`, metode asociate `Ring.empty()`;
- enum-uri: variante fără payload `State.Idle`, variante cu payload
  `Event.Tick(1)`, discriminanți explicți în forma cu bază;
- `match` pe enum-uri: pattern-uri wildcard `_`, literali, variante cu
  sub-pattern-uri (`Tick(n)`) și legare de nume;
- GC mark-and-sweep: rădăcini = globale + stivă, rulat doar la puncte sigure
  între instrucțiuni, prag inițial 1024 de alocări; `BLOW_GC_TRACE=1` arată
  ciclurile pe stderr;
- `blow build fisier.x [fisier.neb]` produce bytecode serializat, iar
  `blow run fisier.neb` îl încarcă direct, fără lexer/parser;
- `blow-runner run fisier.neb` — binar separat (`BLOW_PROFILE_RUNNER`) cu VM
  și loader, fără lexer, parser, verificator sau lowering; refuză sursa `.x`;
- interfețe: `class X from I` verificat structural (metode, aritate, retur),
  atribuire clasă → interfață, dispatch la runtime prin `OP_INVOKE`;
- inferență de tip pentru constructori de clasă/enum, câmpuri și metode;
  accesul la câmp/metodă inexistent pe un tip cunoscut dă `E0208` / `E0218`;
- tipurile inferite se păstrează în symbol table: `val p = Point(...)` permite
  verificarea `p.x` / `p.m()` fără adnotare; reassignarea actualizează tipul
  inferat, iar binding-urile adnotate verifică atribuirea;
- pattern-urile de variantă leagă payload-ul cu tipul declarat în enum:
  `A(p)` unde `A(P)` face `p.x` verificabil, iar aritatea greșită dă `E0204`;
- `self` are tipul clasei în corpul metodelor, deci `self.x` / `self.m()`
  sunt verificate ca orice alt acces pe clasă;
- funcțiile fără adnotare de retur primesc tipul inferat din `return`-uri
  (sau `nil` dacă nu returnează nimic), deci apelurile lor sunt verificate;
- același lucru pentru metode, cu `self` tipat: `b.make().get()` e verificat
  cap-coadă, inclusiv câmpurile de pe rezultat;
- inlining la lowering pentru funcții cu corp-expresie sau corp-bloc (până la
  8 instrucțiuni): argumentele se evaluează o singură dată în localuri
  temporare, `return`-urile sar la sfârșitul regiunii inline, cu gardă
  anti-recursivitate și buget; `BLOW_INLINE_TRACE=1` arată funcțiile
  inline-ate;
- inlining pentru metode apelate prin `self.metodă(...)`, folosind clasa
  curentă; `self` rămâne binding-ul metodei gazdă;
- inferența returului rulează în fixpoint (până la 8 pass-uri), deci
  referințele forward între funcții se rezolvă, iar tipurile cunoscute nu se
  suprascriu;
- `val` / `const` sunt imutabile: atribuirea către ele dă `E0207`; `var`,
  parametrii și `self` sunt tratate explicit;
- câmpurile unui receptor `val` sunt protejate: `p.x = v` dă `E0207`, iar
  apelul unei metode care scrie `self.<câmp>` pe un `val` dă tot `E0207`
  (analiză de efecte pe metodele clasei, cu protecție la cicluri);
- Convolutions rulează la build: constant folding pe întregi, float-uri,
  comparații, `!`, `-` și concatenare de string-uri; dead code elimination
  pentru blocuri după `jump`/`return`/`halt`, ramuri cu condiție constantă
  (`true`/`false`/bool pliat), perechi `push` + `pop` și salturi fără efect;
  jump threading duce `jump`/`jump-if-false` direct la destinația finală;
  propagarea constantelor înlocuiește `GET_LOCAL`/`GET_GLOBAL` cu `CONST`
  într-un bloc de bază, cu invalidare la salturi, apeluri și scrieri;
  `BLOW_OPT_TRACE=1` arată câte instrucțiuni au fost pliate, propagate,
  eliminate și redirecționate;
- funcții cu parametri, apeluri, `return`;
- `print(...)`.

Exemplu:

```neura
func add(a: i32, b: i32): i32 = a + b

var total = 0
for i in 0..5 {
    total = total + add(i, i)
}
print("total:", total)
```

## Ce încă nu rulează

- pattern-uri imbricate în `match` (`Variant(Other(x))`);
- pointeri, `raw`, `native`;
- task-uri, fire;
- semnături criptografice și profile embedded pentru `.neb`.

## Ce încă nu verifică

- recursivitate pură (fără un tip de bază) în inferența returului;
- inlining pentru metode apelate pe alt receptor decât `self`;
- inlining pentru corpuri de peste 8 instrucțiuni;
- mutații prin metode pe câmpuri-container (`self.items.push(...)` nu e
  raportat ca mutație de câmp);
- limitele `raw` / `unsafe`.

## Următorul pas

1. Mutații prin metode pe câmpuri-container.
2. Inlining pe receptori cu tip cunoscut (`p.m()`).
3. Gills: heap-uri separate, după ce intră firele și pointerii.

Notă v0: enum-urile cu bază sunt reprezentate tot ca `V_ENUM`, nu ca întregi
bruti; conversia `as u8` și layout-ul C vor veni cu stratul de reprezentare.

## Cum se rulează

```
bash scripts/sync.sh --build --test
bash scripts/sync.sh --build
```

Cu sanitizers, pe host:

```
make test-asan
```

Pe host:

```
./blow run tests/lang/01-basic.x
./blow build tests/lang/01-basic.x /tmp/01.neb
./blow run /tmp/01.neb
./blow-runner run /tmp/01.neb
```
