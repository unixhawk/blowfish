# Blowfish — analiză de acoperire față de Rust, Zig și Go

Status: cercetare, octombrie 2026.
Scop: identificarea diferențelor reale dintre Blowfish și cele trei limbaje de
referință, cu verdict pentru fiecare.

---

## 1. Metodă și avertisment

Surse consultate: The Rust Reference și Rust Book (generice, traits, const
generics), documentația și ghidurile Zig 0.17/0.18 (comptime, allocators,
error unions), release notes Go 1.20–1.27 (generice, range-over-func,
iteratori, weak pointers).

**Avertisment de onestitate.** „Acoperire completă” este realizabilă la nivel
de **constructe ale limbajului**. Nu este realizabilă la nivel de **ecosistem**:
crates.io, pkg.go.dev și biblioteca standard Zig reprezintă zeci de ani de
muncă. Documentul de față urmărește paritatea pe constructe și identifică
locurile unde putem fi mai buni, nu unde putem avea mai multe biblioteci.

Regula de citire a verdictelor:

- ✅ paritate cu cel puțin unul dintre cele trei
- ⚠️ gap real, de acoperit
- ❌ refuzat conștient
- ⭐ depășim cele trei

---

## 2. Matrice

### 2.1 Tipuri

| Construct | Rust | Zig | Go | Blowfish | Verdict |
|---|---|---|---|---|---|
| generice parametrice | ✅ | ✅ (comptime) | ✅ (1.18+) | ❌ | ⚠️ |
| generice pe constante | ✅ | ✅ | ❌ | ❌ | ⚠️ |
| enum-uri cu date (ADT) | ✅ | ✅ (unions) | ❌ | ✅ | ✅ |
| `match` exhaustiv | ✅ | ✅ | ❌ | ✅ | ✅ |
| interfețe | ✅ traits | ⚠️ manual | ✅ | ✅ (v0.2) | ✅ |
| moștenire | ❌ | ❌ | ❌ | ❌ | ❌ refuzat |
| clase cu semantică de val | ✅ | ✅ | ✅ | ✅ | ✅ |
| string vs bytes separate | ✅ | ✅ | ⚠️ | ⚠️ | ⚠️ |
| întregi cu lățime fixă | ✅ | ✅ | ⚠️ | ✅ | ✅ |
| inferență de tip locală | ✅ | ✅ | ✅ | ✅ | ✅ |
| pattern guards / or-patterns | ✅ | ✅ | ❌ | ⚠️ | ⚠️ |
| destructuring în `match` | ✅ | ✅ | ❌ | ⚠️ | ⚠️ |
| tipuri opționale (`?T`) | ✅ `Option` | ✅ | ❌ | ⚠️ `nil` | ⚠️ |
| operator overloading | ✅ | ❌ | ❌ | ❌ | ❌ refuzat |
| metaprogramare pe tipuri | ⚠️ | ✅ comptime | ⚠️ reflect | ❌ | ⚠️ |

**Gap principal:** genericele. Fără ele, `list` și `map` rămân neparametrizate,
`channel of T` nu există, iar algoritmii generici se scriu cu `any` și `match`.

### 2.2 Memorie

| Construct | Rust | Zig | Go | Blowfish | Verdict |
|---|---|---|---|---|---|
| GC | ❌ | ❌ | ✅ | ✅ host / arenă MCU | ⭐ |
| ownership + borrow checker | ✅ | ❌ | ❌ | ❌ | ❌ refuzat |
| allocator explicit | ⚠️ | ✅ | ❌ | ✅ | ✅ |
| distrugere deterministă | ✅ `Drop` | ✅ `defer` | ✅ `defer` | ⚠️ | ⚠️ |
| detectarea UAF / double free | ✅ compilare | ✅ allocator debug | ✅ GC | ✅ generații | ✅ |
| memorie externă cu capabilități | ❌ | ❌ | ❌ | ✅ granturi | ⭐ |
| zero-copy views | ✅ slices | ✅ slices | ✅ slices | ✅ `slice T` | ✅ |
| layout controlabil | ✅ `repr(C)` | ✅ `extern` | ⚠️ | ✅ `@repr(C)` | ✅ |

**Gap principal:** `defer`/`errdefer`. Fără ele, resursele de host (fișiere,
lock-uri, descriptori) se eliberează manual în `catch`, ceea ce duce la scurgeri.

### 2.3 Concurrency

| Construct | Rust | Zig | Go | Blowfish | Verdict |
|---|---|---|---|---|---|
| task-uri cooperative | ✅ async | ⚠️ în lucru | ✅ goroutines | ✅ `spawn` | ⭐ determinist |
| fire de execuție | ✅ | ✅ | ✅ | ✅ `thread` | ✅ |
| canale | ✅ | ⚠️ std | ✅ | ✅ | ✅ |
| `select` / race | ✅ | ❌ | ✅ | ⏸ | ⚠️ |
| stare partajată cu lock | ✅ | ✅ | ✅ | ✅ `Shared` | ✅ |
| atomics cu ordering | ✅ | ✅ | ✅ | ✅ `atom` | ✅ |
| race detector | ✅ TSan | ❌ | ✅ | ❌ | ⚠️ |
| structured concurrency | ⚠️ scoped | ❌ | ✅ context | ⚠️ | ⚠️ |
| anulare propagată | ✅ | ❌ | ✅ context | ⚠️ | ⚠️ |
| concurență deterministă | ❌ | ❌ | ❌ | ✅ `spawn` FIFO | ⭐ |
| scheduler M:N | ⚠️ runtime | ❌ | ✅ | ⏸ reactor | ⚠️ |

**Gap principal:** anularea structurată. `cancel()` pe un task nu se propagă
către copii; un server are nevoie de un arbore de anulare, ca `context` în Go.

### 2.4 Erori

| Construct | Rust | Zig | Go | Blowfish | Verdict |
|---|---|---|---|---|---|
| excepții | ❌ | ❌ | ❌ | ✅ | ✅ |
| erori ca valori | ✅ `Result` | ✅ error union | ✅ `error` | ✅ status la FFI | ✅ |
| propagare scurtă | ✅ `?` | ✅ `try` | ❌ | ⚠️ | ⚠️ |
| cleanup la eroare | ✅ `Drop` | ✅ `errdefer` | ✅ `defer` | ⚠️ | ⚠️ |
| coduri stabile pentru mașini | ❌ | ❌ | ❌ | ✅ `E0xxx` + JSON | ⭐ |

**Gap principal:** un operator scurt de propagare. `try { ... } catch { throw }`
este verbos comparativ cu `?`.

### 2.5 Metaprogramare

| Construct | Rust | Zig | Go | Blowfish | Verdict |
|---|---|---|---|---|---|
| macro-uri | ✅ | ❌ | ❌ | ❌ | ❌ refuzat |
| evaluare la compilare | ⚠️ `const fn` | ✅ comptime | ❌ | ⚠️ `constExpr` | ⚠️ |
| reflexie de tip | ⚠️ | ✅ `@typeInfo` | ✅ `reflect` | ❌ | ⚠️ |
| serializare derivată | ✅ serde | ✅ comptime | ✅ tags | ❌ | ⚠️ |
| generare de cod | ✅ proc macros | ✅ comptime | ❌ | ❌ | ❌ refuzat |

**Gap principal:** `comptime` limitat. Zig demonstrează că un singur mecanism
poate înlocui generice, macro-uri, reflexie și folding. Noi avem doar
`constExpr` și `size_of`.

### 2.6 Module și pachete

| Construct | Rust | Zig | Go | Blowfish | Verdict |
|---|---|---|---|---|---|
| module | ✅ | ✅ | ✅ | ✅ `::` | ✅ |
| pachete | ✅ Cargo | ✅ `build.zig.zon` | ✅ modules | ✅ `cube` | ✅ |
| lockfile | ✅ | ⚠️ | ✅ | ✅ `cubes.lock` | ✅ |
| workspaces | ✅ | ⚠️ | ✅ | ⏸ `[stack]` | ⚠️ |
| feature flags | ✅ | ✅ opțiuni | ⚠️ tags | ⏸ | ⚠️ |
| build reproductibil | ⚠️ | ✅ | ✅ | ✅ | ✅ |
| artefacte semnate | ❌ | ❌ | ❌ | ✅ planificat | ⭐ |
| audit de capabilități al dependențelor | ❌ | ❌ | ❌ | ✅ `cube audit` | ⭐ |
| fără build scripts | ❌ | ⚠️ | ✅ | ✅ | ✅ |

### 2.7 Unelte

| Unealtă | Rust | Zig | Go | Blowfish | Verdict |
|---|---|---|---|---|---|
| formator | ✅ rustfmt | ✅ `zig fmt` | ✅ gofmt | ⏸ `cube fmt` | ⚠️ |
| teste în limbaj | ✅ | ✅ | ✅ | ⚠️ externe | ⚠️ |
| benchmark | ✅ criterion | ⚠️ | ✅ `B` | ⚠️ extern | ⚠️ |
| documentație generată | ✅ rustdoc | ✅ autodoc | ✅ godoc | ⏸ | ⚠️ |
| LSP | ✅ | ✅ | ✅ | ❌ | ⚠️ |
| debugger | ✅ | ✅ | ✅ | ❌ | ⚠️ |
| profiler | ✅ | ✅ | ✅ pprof | ⚠️ contor pași | ⚠️ |
| race detector | ✅ | ❌ | ✅ | ❌ | ⚠️ |
| registru de pachete | ✅ | ❌ | ✅ | ⏸ Lattice | ⚠️ |

### 2.8 Interop și portabilitate

| Construct | Rust | Zig | Go | Blowfish | Verdict |
|---|---|---|---|---|---|
| FFI C | ✅ | ✅ | ✅ cgo | ✅ `native c` | ⭐ inline |
| C++ | ⚠️ bindgen | ✅ | ❌ | ⚠️ prin C | ⚠️ |
| cross-compile | ⚠️ | ⭐ | ✅ | ✅ profile | ✅ |
| freestanding / `no_std` | ✅ | ✅ | ❌ | ✅ MCU | ⭐ |
| același limbaj MCU → server | ❌ | ⚠️ | ❌ | ✅ | ⭐ |
| WASM | ✅ | ✅ | ✅ | ⏸ | ⚠️ |

### 2.9 Siguranță

| Aspect | Rust | Zig | Go | Blowfish | Verdict |
|---|---|---|---|---|---|
| siguranța memoriei | ⭐ compilare | ✅ moduri safe | ✅ GC | ✅ verificări runtime | ✅ |
| data races | ⭐ compilare | ❌ | ⚠️ detector | ✅ reguli de tip | ✅ |
| escape hatch | `unsafe` | explicit | `unsafe` | `raw`, `native` | ✅ |
| sandbox | ❌ | ❌ | ❌ | ✅ Membrane | ⭐ |
| UB în codul normal | ❌ | ✅ safe modes | ❌ | ✅ | ✅ |

---

## 3. Gap-uri reale, cu prioritate

### P0 — necesare înainte de „servere și jocuri”

| # | Gap | De ce blochează | Fază |
|---|---|---|---|
| 1 | generice parametrice | `list<T>`, `map<K,V>`, `channel of T`, algoritmi | v0.2 |
| 2 | `defer` / `errdefer` | eliberarea resurselor de host fără scurgeri | v0.2 |
| 3 | pattern guards, or-patterns, destructuring | `match` devine incomod pentru stări complexe | v0.2 |
| 4 | iteratori lazy | pipelines fără alocări intermediare | v0.3 |
| 5 | arbore de anulare (`context`) | oprirea unui server și a tuturor conexiunilor | v0.3 |

### P1 — diferențiatori de productivitate

| # | Gap | Fază |
|---|---|---|
| 6 | `comptime` limitat: const eval + reflexie de tip | v0.3 |
| 7 | blocuri `test` și `bench` în limbaj | v0.3 |
| 8 | race detector (TSan pe host) | v0.3 |
| 9 | profiler prin eșantionare | v0.4 |
| 10 | serializare JSON prin reflexie la compilare | v0.4 |

### P2 — maturitate

| # | Gap | Fază |
|---|---|---|
| 11 | LSP | v0.4 |
| 12 | debugger cu DWARF | v0.5 |
| 13 | `cube doc` | v0.5 |
| 14 | feature flags | v0.5 |
| 15 | build incremental | v0.5 |

---

## 4. Ce avem și ei nu au

| Avantaj | Detaliu | Concurent |
|---|---|---|
| concurență deterministă | `spawn` cu coadă FIFO, rezultat reproductibil | niciunul |
| capabilități pentru memorie | granturi cu regiuni, generații, permisiuni | niciunul |
| audit al dependențelor | `cube audit` arată capabilitățile întregului arbore | niciunul |
| artefacte semnate | bytecode semnat, verificat la încărcare | niciunul |
| același limbaj pe MCU și pe server | profile, nu dialecte | niciunul |
| C inline fără build scripts | `native c` + `extern func`, auditat | niciunul la fel |
| diagnostice pentru mașini | coduri stabile, span, JSON | niciunul |
| sandbox prin Membrane | host = kernel, script = proces | doar limbaje embedded |

---

## 5. Ce nu vom încerca să batem

| Aspect | Motiv |
|---|---|
| dimensiunea ecosistemului | ani de contribuții; nu e o cursă pe care o putem câștiga |
| siguranța la compilare a lui Rust | cerem alt compromis: fără borrow checker, cu arenă și granturi |
| adâncimea interop-ului C++ | prin C este suficient pentru scopul nostru |
| maturitatea uneltelor | țintim paritate funcțională, nu ani de lustruire |
| numărul de constructe | mai multe nu înseamnă mai bun; Zig are 580 de linii de gramatică |

---

## 6. Definiția lui „mai bun”

Nu numărăm funcții. Câștigăm pe șapte axe, măsurabile:

1. **Determinism implicit**, cu paralelism real opt-in.
2. **Capabilități** pentru memorie și hardware, nu doar pentru rețea.
3. **Audit de supply chain** la nivel de pachet.
4. **Același limbaj** de la Cortex-M0 la server.
5. **C inline** fără build scripts.
6. **Diagnostice structurate**, gata de consumat de unelte și agenți.
7. **Sandbox** prin construcție, nu prin disciplină.

Pe toate celelalte (biblioteci, maturitate, adopție) suntem în urmă, și este
corect să spunem asta în documentație.

---

## 7. Surse

- Rust Reference: generice, const generics, traits —
  <https://doc.rust-lang.org/reference/items/generics.html>,
  <https://doc.rust-lang.org/book/ch10-00-generics.html>
- Rust Project Goals, const generics (2026) —
  <https://goals.rust-lang.org/2026/const-generics.html>
- Zig overview și comptime —
  <https://ziglang.org/intro/overview>, <https://ziglang.org/documentation/master/>
- Zig 0.17, note de versiune (octombrie 2026)
- Go 1.24 release notes — <https://go.dev/doc/go1.24>
- Go 1.25 release notes — <https://go.dev/doc/go1.25>
- Go range-over-func — <https://go.dev/blog/range-functions>
- Go 1.20–1.27, schimbări de sintaxă (decembrie 2026)
