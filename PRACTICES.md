# Blowfish — practici de implementare (felia 2: AST + parser)

Status: cercetare, decembrie 2026.
Scop: să nu inventăm ce au rezolvat deja Rust, Zig, Go, Clang și Elm, și să
știm exact ce construim în pasul următor.

---

## 1. Metodă

Am consultat documentația oficială (Rust Reference și rustc Dev Guide, Go
spec și „Go: Under the Hood”, Zig docs), literatura de compilatoare
(Stanford CS143, survey-uri de testare a compilatoarelor) și discuții de la
practicieni (r/Compilers, Hacker News). Pentru fiecare decizie am notat dacă
există consens, dezacord sau lipsă de date.

Regula de citire:

- ✅ consens între surse
- ⚠️ dezacord sau compromis
- ⛔ anti-pattern documentat

---

## 2. Parser: scris de mână, recursive descent

**Consens puternic.** Clang, Go, Rust, TypeScript, Swift și Lua au parsere
scrise de mână. Motivele care apar în toate sursele:

| Motiv | Detaliu |
|---|---|
| diagnostice contextuale | parserul generat nu știe ce încercai să scrii; cel scris de mână da |
| mentenanță | codul arată ca gramatica; se modifică fără să lupți cu unealta |
| recuperare pe erori | alegi tu punctele de sincronizare |
| zero dependențe | important pentru un proiect C11 fără build complex |

**Dezacord onest.** Un comentariu HN recent susține că LLM-urile au schimbat
calculele: generarea unui parser durează minute, deci scrisul de mână nu mai
merită. Răspunsul nostru: viteza de generare nu rezolvă calitatea
diagnosticelor, care e exact motivul pentru care alegem parserul de mână. Ne
folosim de AI ca accelerator, dar contractul rămâne cod revizuit de om.

**Decizie:** recursive descent, un token de lookahead, `peek(2)` doar unde
gramatica o cere (`func` declarație vs. lambda, `native c {`).

**Expresii:** precedence climbing (Pratt), nu un lanț de funcții per nivel.
Tabelul de precedență din `SPEC.md` §6.6 devine un singur tabel de date, nu 8
funcții imbricate.

---

## 3. AST: arenă + indici, nu pointeri împrăștiați

**Consens în frontend-urile moderne:** rustc (HIR), Roslyn, rust-analyzer,
Carbon, SWC și Zig țin nodurile într-o arenă plată și le referă prin indici
de 32 de biți.

| Codificare | Copilul este | Câștigi | Plătești |
|---|---|---|---|
| pointeri cu ownership | `Box`/`unique_ptr` | evident, recursiv, rapid de scris | alocări împrăștiate, lifetime în fiecare semnătură |
| **arenă + indici** | `ExprId(u32)` | `Copy`, side tables ieftine, serializare, fără lifetime | bounds check, indici fără tip, dangling silențios |
| plat / SoA | interval în array partajat | cea mai mică memorie | construcție greoaie, debugging greu |

**Recomandarea surselor pentru un prim compilator:** tagged union, pointeri
cu ownership, fără câmp de părinte, span pe fiecare nod, side tables pentru
ce calculează pass-urile. **Recomandarea pentru un frontend care va crește**
(noi): arenă + indici, pentru că vrem caching, serializare și pass-uri
separate.

Compromisul nostru: **arenă + indici tipizați (newtype), layout AoS la
început**. SoA se adaugă doar dacă un profil arată că merită; sursele avertizează
că SoA își plătește ergonomia doar la pass-uri care citesc selectiv coloane.

Reguli care nu se negociază:

- **Span pe fiecare nod**, pus mecanic la construcție.
- **Fără pointeri către părinte.** Ce are nevoie de părinte folosește o side
  table.
- **O singură formă canonică per construct.** Dacă două encodări pot
  reprezenta același program, un pass o va trata greșit.
- **Desugaring la o graniță clară.** Parserul nu normalizează semantic; un
  pass separat de lowering face asta.
- **Internează identificatorii** la construcție și compară prin id.

---

## 4. Recuperarea pe erori: panic mode, cu reguli

**Consens:** parserul nu se oprește la prima eroare, dar nici nu inventează
erori. Tehnica dominantă în parsere scrise de mână este panic mode cu seturi
de sincronizare alese de mână.

Reguli preluate din literatură și din Go:

| Regulă | De ce |
|---|---|
| seturi de sincronizare **alese de mână**, nu FOLLOW | FOLLOW e prea larg; resincronizezi imediat și raportezi aceeași eroare |
| `EOF` în fiecare set | altfel o acoladă lipsă la final consumă tot fișierul |
| garantează progresul | dacă recuperarea nu consumă nimic, forțează un token |
| suprimă duplicatele la același offset | elimină majoritatea raportărilor în cascadă |
| plafon de erori consecutive | 10–20, apoi oprește |
| nu raporta un token valid | detectează înainte de a consuma tokenul vinovat |
| repară doar unde e neambiguu | virgule și paranteze da; operatori, nu |
| dacă ai reparat, nu emite cod | un „parse cu erori” nu trebuie să producă bytecode |

**Decizie:** seturi explicite per construct:

```
SYNC_DECL  = { use, const, val, var, func, fn, class, enum, interface,
               extern, native, pub, EOF }
SYNC_STMT  = { val, var, if, while, for, repeat, match, try, return,
               break, continue, throw, raw, spawn, wait, RBRACE, EOF }
SYNC_EXPR  = { COMMA, RPAREN, RBRACKET, RBRACE, NEWLINE, EOF }
```

---

## 5. Diagnostice: ce spun Elm și Rust

**Elm** a arătat că diferența nu vine din algoritm, ci din UX:

- arată codul exact cum l-a scris utilizatorul, cu numere de linie;
- fiecare mesaj are un hint concret;
- culoare pentru problemă, albastru ca separator între mesaje;
- context sus, detaliu jos, ca să poți citi doar primul rând.

**Rust** are un ghid de stil care se aplică direct la noi:

| Regulă rustc | Aplicare la Blowfish |
|---|---|
| nivel, cod, mesaj, span primar, spanuri secundare, note, help | modelul `BlowfishError` extins |
| mesaje cu literă mică, fără punct final | da |
| codul și identificatorii între backticks | da |
| cel mai mic span care descrie problema | da |
| fără mesaje duplicate pentru aceeași eroare | da |
| „illegal” e interzis; „invalid” sau specific | da |
| `help` = ce poate face utilizatorul; `note` = restul | separare clară |
| sugestii cu nivel de încredere (applicability) | util pentru `blow fix` |

**Caleb Meredith** adaugă perspectiva IDE-first: mesajele trebuie să încapă
într-un tooltip, deci o frază; nu repeți informația din cod, o referențezi.

**Decizie:** extindem `BlowfishError` cu:

```c
typedef enum { BLOW_SEV_ERROR, BLOW_SEV_WARNING, BLOW_SEV_NOTE } BlowSeverity;
typedef enum { BLOW_APPLY_MACHINE, BLOW_APPLY_MAYBE, BLOW_APPLY_MANUAL } BlowApplicability;

typedef struct {
    BlowSeverity      severity;
    const char       *code;        /* "E0101" */
    BlowfishSpan      primary;
    BlowfishSpan      secondary[2];
    const char       *message;     /* o frază, literă mică */
    const char       *label;       /* textul de sub span */
    const char       *help;        /* poate fi NULL */
    BlowApplicability applies;     /* pentru fix-uri automate */
} BlowDiagnostic;
```

---

## 6. Testarea: straturi, nu un singur tip

Literatura distinge șapte straturi; pentru felia 2 ne trebuie primele patru.

| Strat | Ce prinde | La noi |
|---|---|---|
| unit | contracte izolate | funcții de parser pe tokeni |
| **golden** | orice schimbare de AST sau mesaj | `tests/parser/*.expected` |
| **round-trip** | asimetrii printer/parser | după ce avem `cube fmt` |
| **proprietăți** | panic, span invalid, progres | parserul nu panică pe input arbitrar |
| conformance | limbajul real | `tests/lang/*.x` |
| diferențial | două implementări | mai târziu |
| fuzzing | inputuri la care nu te-ai gândit | după conformance |

Reguli pentru goldens, din surse:

- actualizarea unui golden se face **explicit** și se citește diff-ul;
- un golden lipsă e eșec, nu se creează automat;
- output determinist: fără căi absolute, fără contoare globale, fără ordine
  nedeterministă;
- nu supra-specifica: dacă fiecare schimbare de nume intern strică golden-ul,
  nimeni nu mai citește diff-urile.

**Decizie:** `blow parse <file.x>` produce un dump stabil, fără adrese de
memorie. Pentru erori, testele așteaptă `cod + linie + coloană + mesaj`, nu
textul complet colorat.

---

## 7. Performanță și memorie

| Practică | Sursă | La noi |
|---|---|---|
| o arenă per fază | OriLang, rustc | arenă de parsare, eliberată după verificare |
| alocare în bloc, nu per nod | toate sursele | arena |
| internează string-urile | Senior Stack | tabel de identificatori |
| nu stoca poziții absolute în noduri partajate | Senior Stack | span relativ la chunk, offset în chunk |
| măsoară înainte de SoA | surse | AoS până la profil |
| limită de recursivitate | securitate | `max_depth` și în parser, nu doar în VM |

---

## 8. Anti-pattern-uri confirmate

| Anti-pattern | De ce |
|---|---|
| parser generator pentru un limbaj nou | diagnostice sărace, luptă cu unealta |
| FOLLOW ca set de sincronizare | prea larg, cascadă de erori |
| raportarea tokenului următor | arată în locul greșit |
| reparare care acceptă input invalid | compilezi ceva ce nu e în limbaj |
| pointeri către părinte în AST | cicluri, mutație, memorie |
| două encodări pentru același construct | bug-uri invizibile în pass-uri |
| goldens actualizate fără review | testul apără bug-ul |
| mesaje care repetă codul | zgomot; referențiază span-ul |

---

## 9. Ce facem concret în felia 2

1. `src/ast.h/.c` — arenă de noduri, indici tipizați (`DeclId`, `StmtId`,
   `ExprId`, `TypeId`), span pe fiecare nod, fără părinte.
2. `src/parser.h/.c` — recursive descent + precedence climbing; `NEWLINE` ca
   separator; `skip_newlines()` doar în punctele permise de gramatică.
3. Recuperare: seturi `SYNC_*`, suprimare duplicate, plafon 20 de erori,
   `EOF` în toate seturile.
4. `src/diag.h/.c` — `BlowDiagnostic` cu span primar/secundar, `help`,
   `applicability`.
5. `blow parse <file.x>` — dump de AST stabil, plus diagnosticile pe stderr.
6. `tests/parser/` — golden-uri pentru AST și pentru erori (cod + poziție).
7. `tests/parser/errors/` — cel puțin: acoladă lipsă, `val` fără inițializare,
   `else` orfan, `match` fără acolade, `native c` neterminat.

Ordinea de implementare: declarații simple (`val`, `var`, `const`, `func`) →
expresii → blocuri și control → clase și enum-uri → `match`/`try` → restul.
La fiecare pas, un golden nou.

---

## 10. Surse

- Rust Compiler Dev Guide — diagnoze:
  <https://rustc-dev-guide.rust-lang.org/diagnostics>
- Rust Blog — „Shape of errors to come”:
  <https://blog.rust-lang.org/2016/08/10/Shape-of-errors-to-come/>
- Elm — „Compiler Errors for Humans”:
  <https://elm-lang.org/news/compiler-errors-for-humans>
- Caleb Meredith — „Writing Good Compiler Error Messages”:
  <https://calebmer.com/2019/07/01/writing-good-compiler-error-messages.html>
- Go: Under the Hood — parser și recuperare:
  <https://golang.design/under-the-hood/en/part5toolchain/ch15compile/parse/>
- Stanford CS143 — error handling în recursive descent (PDF):
  <https://web.stanford.edu/class/archive/cs/cs143/cs143.1112/materials/lectures/lecture06.pdf>
- „Don’t Panic! Better, Fewer, Syntax Errors for LR Parsers”:
  <https://arxiv.org/html/1804.07133v4>
- Error recovery în recursive descent (2026):
  <https://mercemay.com/articles/compilers/lexing-and-parsing/error-recovery-recursive-descent/>
- Designul nodurilor AST:
  <https://www.engineer-atlas.dev/compilers/learn/ast-node-design>
- Flat AST (SWC, inspirație Zig):
  <https://next.swc.rs/architecture/flat-ast>
- Arenă + indici, SoA (OriLang):
  <https://ori-lang.com/docs/compiler-design/02-intermediate-representation/>
- „Flattening ASTs”, Adrian Sampson:
  <https://www.cs.cornell.edu/~asampson/blog/flattening.html>
- Testarea compilatoarelor (differential, round-trip, fuzzing):
  <https://viscosity.dev/book/chapters/097-testing-compilers-differential-round-trip-fuzzing-and-shrink/>
- Testarea gramaticilor:
  <https://syntaxir.dev/docs/guide/testing-grammars/>
- Golden-file testing:
  <https://kindatechnical.com/compiler-design/testing-debugging-and-fuzzing-your-compiler>
- r/Compilers — parser generator vs. scris de mână:
  <https://www.reddit.com/r/Compilers/comments/1lyqgfu/parser_generator_or_a_handwritten_parser/>
- Hacker News — „Parser generators vs. handwritten parsers”:
  <https://news.ycombinator.com/item?id=28258945>
- Hacker News — recursive descent și mesaje de eroare:
  <https://news.ycombinator.com/item?id=31311218>
