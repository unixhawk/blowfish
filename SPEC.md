# Blowfish — Specificație

Versiune: `0.1.0-draft`
Status: design, fără implementare
Autor: Paul + asistent
Sursa de adevăr pentru limbaj, runtime și API-ul de embedding.

Convenții de citit documentul:

- **✅ DECIS** — închis, se implementează ca atare.
- **🟡 PROPUS** — argumentat și recomandat, dar încă neconfirmat explicit.
- **⏸ AMÂNAT** — conștient lăsat pentru o versiune viitoare.

---

## 1. Scop și non-scopuri

### 1.1 Scop

Blowfish este un limbaj de scripting **embedded**: rulează în interiorul unui
proces gazdă scris în C, care îi injectează explicit toate capabilitățile
(I/O, timp, hardware). Gazda decide ce poate face scriptul; scriptul nu are
acces implicit la nimic.

Obiective, în ordine:

1. **Embeddable** — un header public, o bibliotecă statică, zero dependențe.
2. **Low-level** — layout controlabil, lățimi fixe, acces la registre.
3. **Determinist prin implicit** — codul fără `thread` produce același output
   pentru același input. Paralelismul real (`thread`) este opt-in și renunță
   explicit la această garanție.
4. **Generabil** — gramatică fără ambiguități, o singură formă canonică per
   construct, diagnostic structurat.

### 1.2 Non-scopuri (v0.1)

- Moștenire între tipuri, vtable-uri implicite.
- Garbage collector.
- Preempțiune. Task-urile `spawn` sunt cooperative; `thread` este opt-in și
  folosește exclusiv `Shared`, `atom` și canale (§4.8).
- Memorie partajată implicită între task-uri: nu există.
- Preprocesor, macro-uri, `goto`.
- Acces la memorie în afara regiunilor acordate explicit de host.
- Fabricarea de pointeri din întregi (adrese numerice).
- Generice, traits, pattern matching pe valori arbitrare.
- Rețea, filesystem, procese — toate vin de la host, ca funcții injectate.
- Compatibilitate sintactică cu orice limbaj existent.

---

## 2. Linie de descendență

Regula de bază: **fiecare strat are un singur părinte autoritar.** Când doi
părinți vor același strat, unul pierde. Combinația funcționează doar prin
separare de responsabilități.

| Strat | Părinte | Luăm | Refuzăm explicit |
|---|---|---|---|
| Model de execuție | **C** | explicit, fără magie, ordine de evaluare fixă | pointeri manuali, UB, preprocesor, `int` dependent de platformă |
| Backend | **propriu** | bytecode compact, VM mică, compilare pe host | codegen nativ, JIT, auto-modificare de cod |
| Concurrency | **Go** | task-uri cooperative pornite cu `spawn` | preempțiune, thread-uri reale, memorie partajată |
| Memorie | **C** | alocare prin allocator injectabil, valori pe stivă/arenă | `malloc` vizibil din script |
| Disciplină | **Rust** | imutabil by default, conversii explicite, `match` exhaustiv, overflow verificat | borrow checker, lifetimes, traits, generice (v0.1) |
| Suprafață sintactică | **Go** | puține constructe, o singură formă canonică, formatator obligatoriu | zero values, `error` ca return secundar, `nil` interface |
| Script embedded | **PHP** | scriptul trăiește în gazdă, context injectat, map ordonat după inserție | `$`, `==` loose, auto-vivification, variabile globale implicite, erori silențioase |
| Erori în script | **PHP** | `try`/`catch`, stack trace cu span | suprasemănarea erorilor, `@` |
| Erori la graniță FFI | **Rust → C ABI** | status codes + out-params | unwinding prin C |
| Stringuri | **C + PHP** | bytes imuabili, length-prefixed, first-class | encoding implicit, string-uri terminate cu NUL ca semantică |

### 2.1 De ce PHP e relevant, nu ridicol

PHP a fost proiectat ca limbaj de scripting **embeddable într-un proces gazdă**
(serverul web). Asta e exact problema pe care o rezolvă Blowfish, cu un host
diferit. De la PHP luăm modelul de integrare și map-urile ordonate; refuzăm
modelul de tipare lejeră.

### 2.2 Anti-caracteristici (refuzate deliberat)

Acestea sunt lucruri pe care limbajul **nu** le va avea niciodată, nu doar
„nu încă”:

- Conversii implicite între tipuri.
- Truthiness (`if 0`, `if ""`, `if []`).
- Auto-vivificare de structuri de date.
- Variabile globale implicite.
- Ordine de evaluare nespecificată.
- Comportament nedefinit în codul scris în Blowfish. Singura excepție declarată
  este `native`, unde C-ul poate face orice.
- Erori care întorc `nil` în loc să semnaleze.

---

## 3. Profile de build

✅ **DECIS** — ambele profile, MCU ca referință.

### 3.1 `BLOW_PROFILE_MCU` (referință)

- Fără libc în nucleu: fără `malloc`, fără `stdio`, fără `format`.
- Arena dintr-un buffer fix furnizat de host.
- Fără heap alocat de runtime.
- Float opțional, compilat complet din build cu `BLOW_NO_FLOAT`.
- Mesaje de eroare = cod + span, fără formatare de string.
- Sursa vine ca buffer de la host; fără loader de fișiere.
- Limite obligatorii: pași, bytes, adâncime.
- `map` cu capacitate maximă fixată la compilare.

### 3.2 `BLOW_PROFILE_HOST`

- Arenă alocată prin `alloc`/`dealloc` din `BlowfishConfig`.
- Float complet (`f32`, `f64`), formatare de mesaje.
- Loader de fișiere și REPL.
- `map` dinamic.
- Limite implicite generoase, dar prezente.

### 3.3 Regula de aur

Orice funcționalitate care nu poate fi exprimată în profilul MCU trebuie fie
eliminată, fie marcată explicit ca disponibilă doar în profilul HOST. Nu
există „o versiune separată” a limbajului.

---

## 4. Model de execuție și compilare

✅ **DECIS** — compilare la bytecode pe host, execuție pe VM.

Decizia 003 (tree-walking) este **înlocuită** de decizia 021. Parserul și
AST-ul rămân necesare; se schimbă doar backend-ul.

### 4.1 Pipeline

```
sursă .x
   │ lexer
   ▼
tokeni
   │ parser
   ▼
AST
   │ verificare
   ▼
AST verificat
   │ lowering
   ▼
bytecode
   │ optimizare L1
   ▼
bytecode final .neb
   │ serializare
   ▼
══════════ granița build / run ══════════
   │ încărcare + verificare integritate
   ▼
VM → execuție
```

### 4.2 Două artefacte, două binare

| Unealtă | Ce conține | Unde rulează |
|---|---|---|
| `cube build` / `blow build` | lexer, parser, verificare, lowering, optimizer | host, la dezvoltare |
| `blow-runner run` | VM + loader de bytecode; **fără lexer și parser** | device |

Build-ul de runner se compilează cu `BLOW_PROFILE_RUNNER`; în v0 este ținta
`make blow-runner`, iar binarul acceptă doar `.neb`. Pe un MCU asta
economisește flash și elimină complet suprafața de atac a parsării sursei la
runtime.

### 4.3 Etape

1. **Lexer** — tokeni cu span.
2. **Parser** — AST. La prima eroare sintactică se raportează și se oprește.
3. **Verificare** — pass separat, înainte de orice execuție:
   tipuri declarate, variabile și funcții definite, aritate, mutabilitate,
   exhaustivitate `match`, limite `raw`, dovezi de bounds pentru pointeri,
   calculul stivei maxime per funcție.
4. **Lowering** — AST → bytecode; fiecare funcție devine un chunk cu frame de
   dimensiune fixă, cunoscută la build.
5. **Optimizare L1** — constant folding, dead code elimination, jump
   threading. Vezi `BENCHMARKS.md` §7.
6. **Serializare** — format `.neb`, deterministic, byte cu byte.

### 4.4 Formatul bytecode-ului

- **Mașină pe stivă.** Frame-urile au dimensiune fixă, calculată la build;
  stiva de frame-uri e prealocată la `max_depth`. Nicio creștere dinamică.
- **Instrucțiuni cu lungime variabilă**: 1 byte opcode + operanzi varint.
  Constantele sunt indexate într-un pool per chunk.
- **Opcode-uri tipizate** (`i32_add`, `f64_mul`, `str_concat`, `u8_load_vol`)
  plus un fallback generic (`add_any`) pentru cazurile fără fapte de tip.
- **Tabelă de handlere** pentru `try`/`catch`, cu intervale de instrucțiuni.
- **Span-uri** într-o tabelă laterală, delta-encodate. Se pot elimina la
  build (`--strip-debug`) păstrând doar span-ul de funcție.
- **Imutabil la runtime.** Fără auto-modificare, fără W^X. Pentru embedded,
  asta înseamnă că bytecode-ul poate sta în flash direct.
- **Integritate**: hash la build, semnătură opțională, verificare la încărcare.

Header `.neb` v1, implementat acum (little-endian, fără padding):

| Câmp | Bytes | Semnificație |
|---|---|---|
| magic | 4 | `BLOW` |
| version | 2 | `1` |
| flags | 2 | `0` în v1 |
| hash | 4 | FNV-1a asupra corpului |
| main_chunk | 4 | indexul chunk-ului de start |
| global_count | 4 | numărul de globale |
| chunk_count | 4 | numărul de chunks |
| name_count | 4 | tabela de nume |
| method_count | 4 | tabela de metode |
| field_count | 4 | tabela de câmpuri |

Corpul, în ordine: chunks (cod, pool de constante, aritate, local_count),
nume, metode `(clasă, nume, chunk, aritate)`, câmpuri `(clasă, nume)`.
Constantele acceptate în v1: `nil`, `bool`, `int`, `float`, `string`.

`blow build fisier.x [fisier.neb]` produce fișierul; `blow run fisier.neb`
îl încarcă fără lexer/parser. Seria de bytes este deterministă pentru același
program. Hash-ul de 16 bytes (BLAKE2s) și semnătura rămân pentru profilele
embedded.

### 4.5 Determinism

- Stiva maximă per funcție e calculată la build, nu la runtime.
- VM-ul nu alocă altceva decât din arenă.
- Contorul de pași trebuie să fie **identic pe orice host** pentru același
  bytecode și același input. Diferența este un bug de semantică.
- Execuția este single-threaded în codul fără `thread`. VM-ul nu este reentrant
  și nu folosește atomics în afara primitivelor de concurență din §4.8.
- Programele care folosesc `thread` sunt **exceptate** de la aceste garanții:
  interleaving-ul nu este specificat.

Ordinea de evaluare este **stânga-dreapta, de sus în jos**, fără excepții.
`&&` și `||` fac scurtcircuit. Restul expresiilor își evaluează toți
operanzii.

### 4.6 Convolutions — pipeline-ul de optimizare

✅ **DECIS** — lanțul de optimizări se numește **Convolutions**. Fiecare pass
este un **filter**.

| Filter | Ce face | Nivel |
|---|---|---|
| `fold-const` | pliază expresii constante, inclusiv `size_of` / `align_of` / `offset_of` | L1 |
| `drop-dead` | elimină cod fără efect observabil | L1 |
| `thread-jumps` | rescrie salturi către salturi | L1 |
| `fuse-super` | fuzionează secvențe frecvente într-o singură instrucțiune | L2 |
| `specialize` | specializează opcode-uri generice pe baza faptelor de tip din verificare | L3 |
| `escape` | mută pe stivă alocările care nu scapă din funcție | L4 |

Reguli:

- Ordinea filtrelor este fixă, declarată într-un tabel în cod, nu descoperită
  la runtime.
- Fiecare filter declară invariantă de intrare și invariantă de ieșire.
- Filtrele sunt idempotente: rularea de două ori nu schimbă bytecode-ul.
- Fiecare filter are un test care arată că nu produce regresie pe niciun
  workload din `BENCHMARKS.md`.
- `cube build --report=convolutions` afișează ce a schimbat fiecare filter.
- Cod: `blow_pass_fold_const`, nu `convolve_fold`. Numele metaforic apare în
  documentație și în output, niciodată în identificatori.

Niciun filter nu se activează fără cifre din `BENCHMARKS.md`.

| Nivel | Ce conține | Când | Poartă de intrare |
|---|---|---|---|
| L0 | nimic — referință corectă | v0.1 | — |
| L1 | `fold-const`, `drop-dead`, `thread-jumps` | v0.1 | — |
| L2 | sloturi statice, direct threading, `fuse-super` | v0.2 | L0/L1 verzi pe toate benchmark-urile |
| L3 | `specialize` — opcode-uri tipizate din faptele verificării | v0.3 | membră măsurată, nu estimată |
| L4 | `escape` — alocare pe stivă | v0.3+ | presiune pe arenă dovedită |

---

### 4.7 Spawn, await și task-uri

✅ **DECIS** — task-uri cooperative cu scheduler determinist. Sintaxa este
rezervată și documentată acum; execuția se implementează în v0.2.

#### Modelul

- `spawn <call>` pornește o funcție ca task și întoarce un handle `task`.
- Task-ul nu rulează imediat: intră în coada de runnable, în ordine FIFO.
- `await` suspendă task-ul curent până când task-ul țintă se termină și
  întoarce valoarea acestuia. Dacă task-ul a eșuat, excepția se propagă în
  apelant.
- **Un singur fir de execuție.** Comutarea se face doar la puncte explicite:
  `await`, `yield()`, `send`, `recv`. Fără preempțiune.
- Scheduler: coadă FIFO, round-robin. Ordinea de rulare este deterministă,
  deci și numărul de instrucțiuni executate este determinist.

#### Exemplu

```blow
func citeste_uart(uart: ptr UartRegs): string {
    var out = ""
    while out.len() < 64 {
        raw {
            if uart.status & RX_READY != 0 {
                out = out + byte_to_string(uart.data)
            }
        }
        yield()
    }
    return out
}

func main() {
    val job = spawn citeste_uart(regs)
    val cadru = job.await()
    print(cadru)
}
```

#### Reguli

| Regulă | Detaliu |
|---|---|
| ordine | task-urile pornesc în ordinea `spawn`, rulează FIFO |
| `await` pe task terminat | întoarce imediat valoarea, fără comutare |
| `await` repetat | întoarce aceeași valoare; rezultatul e păstrat |
| `await` pe sine | `E0605` |
| anulare | `job.cancel()` marchează task-ul; oprirea se face la următorul punct de suspendare, iar un `await` ulterior dă `E0603` |
| excepții | nu traversează granița task-ului; se propagă la `await` |
| task neatins | dacă se termină cu excepție și nimeni nu face `await`, eroarea se raportează la finalul programului |
| deadlock | toate task-urile blocate, niciunul runnable → `E0604` |

#### Memorie

- Fiecare task are propriul frame stack, dimensionat la build.
- Subsistemul **Gills** este partajat, dar alocările sunt serializate de
  scheduler: nu există concurență reală, deci nu există race conditions.
- Numărul maxim de task-uri simultane este o constantă de build: implicit 4
  pe profilul MCU, 64 pe HOST. Depășirea → `E0602`.

#### De ce `spawn` nu folosește fire

| Motiv | Consecință |
|---|---|
| determinism | contorul de instrucțiuni rămâne reproductibil (`BENCHMARKS.md`) |
| MCU fără OS | pe Cortex-M0 nu există thread-uri |
| fără memory ordering | nu raționăm despre bariere între task-uri |
| fără lock-uri | nu există deadlock prin lock, doar prin așteptare ciclică |

Thread-urile reale, dacă vor exista vreodată, se adaugă ca modul separat pe
profilul `host`, marcate explicit ca nedeterministe. Nu intră în limbajul de
bază.

#### Canale

Canalele sunt comune cu `thread` (vezi §4.8) și funcționează identic între
task-uri.

```blow
val ch = channel(cap: 8)
spawn producer(ch)
spawn consumer(ch)
```

- Capacitate fixă, ordine FIFO, un singur consumator per mesaj.
- `send` pe un canal plin suspendă task-ul, nu blochează VM-ul.
- Nu există memorie partajată mutabilă între task-uri.

### 4.8 Threads — paralelism real

✅ **DECIS** — `thread` oferă paralelism real, pe fire de execuție separate.

#### Modelul

- `thread f(args)` pornește `f` pe un fir nou și întoarce un handle `thread`.
- `t.join()` așteaptă terminarea firului și propagă excepția, dacă a existat.
- Firele rulează cu adevărat în paralel pe core-uri diferite, când platforma le are.
- `spawn` în interiorul unui fir creează task-uri cooperative **locale acelui
  fir**. Fiecare fir are propriul scheduler cooperativ și propria zonă de
  memorie în Gills.
- `spawn` și `thread` sunt ortogonale: `thread` = paralelism hardware,
  `spawn` = concurență cooperativă în interiorul unui fir.

#### Determinism

- Programele fără `thread` rămân deterministe.
- Orice program cu `thread` este **nedeterminist**: ordinea de intercalare nu
  este specificată.
- Build `--deterministic` respinge `thread` la compilare (`E0803`).

#### Granița de memorie

| Entitate | Poate traversa între fire? |
|---|---|
| primitive, `string` | da, prin copiere |
| `list`, `map`, `class` | da, prin **move** |
| `Shared`, `atom`, `channel` | da |
| `ref T`, `ptr T` | nu → `E0801` |
| closure care capturează `ref` / `ptr` | nu → `E0801` |

- După move, valoarea din expeditor devine inutilizabilă → `E0802`.
- Starea partajată se face doar prin `Shared` (lock pe closure), `atom`
  (ordering explicit) sau canale. Nu există a patra cale.
- `Shared` acceptă doar primitive și clase `@repr(C)`, fără referințe la heap.
  `atom T` acceptă doar primitive.
- Canalele copiază containerele în heap-ul destinatarului; nu transferă
  referințe.

Regulile de mai sus sunt consecința faptului că fiecare fir are heap propriu
(§9.1): fără ele ar apărea pointeri între heap-uri, iar colectorul unui fir ar
trebui să inspecteze obiectele altui fir.

#### `Shared` și `atom`

```blow
class Counter {
    value: u32

    func init(): Counter = Counter(value: 0)
}

func bump(c: Shared) {
    c.lock(func(x) {
        x.value += 1
    })
}

func main() {
    val counter = Shared(Counter.init())

    val t1 = thread bump(counter)
    val t2 = thread bump(counter)

    t1.join()
    t2.join()

    counter.lock(func(c) {
        print("total:", c.value)
    })
}
```

`lock` ține lock-ul exact pe durata funcției primite. Nu poți uita să deblochezi,
pentru că nu ai acces la valoare în afara closure-ului.

```blow
val ready = atom(false)

// într-un fir
ready.store(true, release)

// în altul
if ready.load(acquire) {
    consume()
}
```

Ordini disponibile: `relaxed`, `acquire`, `release`, `acqrel`, `seqcst`.
Nu există valoare implicită; ordering-ul se scrie mereu.

#### Comunicarea între fire

Trei primitive, toate sigure prin construcție. Nu există a patra cale.

| Primitivă | Model | Determinism |
|---|---|---|
| `channel` | mesaje FIFO, capacitate fixă | da, cu un singur consumator |
| `Shared` | stare partajată, acces doar sub lock | nu |
| `atom` | operații atomice cu ordering explicit | nu, dar fără lock |

**Canale.** Sunt primitiva principală și funcționează identic între fire și
între task-uri `spawn`.

```blow
func producer(ch: channel) {
    for i in 0..100 {
        ch.send(i)
    }
    ch.close()
}

func consumer(ch: channel): u32 {
    var sum: u32 = 0
    while true {
        try {
            sum += ch.recv()
        } catch e {
            if e.code == "channel_closed" {
                break
            }
            throw e
        }
    }
    return sum
}

func main() {
    val ch = channel(cap: 8)

    val p = thread producer(ch)
    val c = thread consumer(ch)

    p.join()
    print("sumă:", c.join())
}
```

Reguli:

- `cap` este fixat la creare și trebuie să fie cel puțin 1. Nu există canale
  nelimitate; memoria este astfel previzibilă.
- `send` pe un canal plin suspendă expeditorul. `recv` pe un canal gol suspendă
  consumatorul. Nu se pierde niciun mesaj și nu se consumă CPU în așteptare.
- `close()` permite consumatorului să golească ce a mai rămas, apoi `recv`
  aruncă `E0606`. Un `send` pe un canal închis este eroare.
- **Un singur consumator** produce ordine deterministă a mesajelor. Cu mai
  mulți consumatori, ordinea este nedeterministă.
- Valorile trimise respectă regulile de la „Granița de memorie”: primitive prin
  copiere, containere prin move, `ref`/`ptr` respinse cu `E0801`.
- Handle-urile de `channel`, `Shared` și `atom` **pot** traversa granița dintre
  fire. Sunt sigure prin construcție, nu prin disciplină.

**Blocaje.** Un program cu fire poate ajunge în deadlock dacă toate firele
așteaptă pe canale. VM-ul nu poate demonstra absența deadlock-ului, dar
`limits.deadline_ms` al host-ului se aplică întregului program, inclusiv
firelor, și abandonează execuția cu `E0403`. Pe un device embedded, asta este
plasa de siguranță care împiedică un deadlock să blocheze sistemul.

#### Comparație cu `spawn`

| | `spawn` | `thread` |
|---|---|---|
| execuție | cooperativă, un fir | fir separat, paralel |
| determinism | da, coadă FIFO | nu |
| memorie | arena firului curent | heap propriu (GC pe host) |
| cost | frame din arenă | stack de sistem |
| anulare | cooperativă | cooperativă |
| MCU single-core | da | `E0803` |

#### Profile

| Țintă | `thread` |
|---|---|
| host | pthreads / thread pool |
| MCU multicore (RP2040, STM32H7, ESP32) | fire pe al doilea core |
| MCU single-core | `E0803` |
| build `--deterministic` | `E0803` |

#### Exemplu

```blow
func worker(id: u32): u32 {
    var sum: u32 = 0
    for i in 0..1000 {
        sum += id * i
    }
    return sum
}

func main() {
    val t1 = thread worker(1)
    val t2 = thread worker(2)

    val a = t1.join()
    val b = t2.join()

    print(a + b)
}
```

### 4.9 I/O asincron

✅ **DECIS** — VM-ul integrează un reactor de I/O în scheduler.

#### Modelul

- Host-ul înregistrează un reactor: epoll pe Linux, kqueue pe BSD, IOCP pe
  Windows, sau callback-uri proprii pe MCU.
- Operațiile de I/O sunt apeluri care **suspendă task-ul**, nu firul:

```blow
val conn = server.accept()      // suspendă task-ul până vine o conexiune
val n    = conn.read(buf)       // suspendă până există date
conn.write(msg)                 // suspendă dacă socket-ul e plin
```

- Scheduler-ul înregistrează descriptorul în reactor și reia task-ul când
  acesta devine gata.
- `spawn` și reactorul lucrează împreună: un task care așteaptă I/O nu consumă
  CPU și nu blochează celelalte task-uri.

#### Consecințe

| Aspect | Detaliu |
|---|---|
| scalare | mii de conexiuni cu un singur fir de execuție |
| determinism | codul cu I/O este nedeterminist, ca și cel cu `thread` |
| backpressure | `read` și `write` pot întoarce mai puțin decât s-a cerut; se folosesc `slice` |
| timeout | se rezolvă prin `limits.deadline_ms` sau prin primitivele host-ului |
| MCU | fără reactor; apelurile host trebuie să fie scurte și neblocante |

#### Interfața host-ului

```c
typedef struct {
    int  (*register_fd)(void *ud, int fd, uint32_t events, void *token);
    int  (*unregister_fd)(void *ud, int fd);
    int  (*wait)(void *ud, int timeout_ms);
} BlowfishReactor;
```

VM-ul nu deschide fișiere, nu creează socket-uri și nu știe ce e un port.
Totul vine prin capabilități de la host, iar reactorul doar îi spune când un
descriptor este gata.

## 5. Model de valori

### 5.1 Tipuri primitive

| Tip | Semnificație |
|---|---|
| `nil` | absența unei valori; singura valoare nespecificată |
| `bool` | `true` / `false` |
| `i8` … `i64` | întregi cu semn, lățime fixă |
| `u8` … `u64` | întregi fără semn, lățime fixă |
| `usize` | index/offset, lățimea pe care runtime-ul o poate adresa |
| `f32`, `f64` | virgulă mobilă (absent în build `BLOW_NO_FLOAT`) |
| `string` | secvență imuabilă de bytes, length-prefixed, fără encoding impus |
| `list` | secvență dinamică, ordonată |
| `map` | dicționar; **ordinea de iterare este ordinea de inserție** (de la PHP) |
| `ref T` | referință explicită la o valoare de tip `T` |
| `ptr T` | pointer către `T`, valid doar în interiorul unei regiuni acordate de host |
| `slice T` | vedere zero-copy `(pointer, lungime)` peste memorie acordată |
| `task` | handle de task, produs de `spawn`; rezultatul e inferat |
| `thread` | handle de fir de execuție, produs de `thread` |
| `Shared` | celulă de stare partajată între fire; acces doar prin `lock` |
| `atom T` | valoare atomică, cu ordering explicit la fiecare acces |
| `channel` | coadă FIFO cu capacitate fixă, între task-uri și fire |

Nu există tipul `int` și nu există `float` ca alias. Lățimea se scrie mereu.

### 5.2 Literali

- Întreg zecimal: `42` → tip implicit `i32`.
- Suprascriere: `42u8`, `0xFFu16`.
- Float: `3.14` → `f64`; `3.14f32` pentru `f32`.
- String: `"text"`, cu escape-uri `\n \t \\ \" \0 \xNN \u{...}`.
- `true`, `false`, `nil`.
- `nil` este și valoarea pointerului nul: orice `ptr T` poate fi `nil`, iar
  dereferențierea lui produce `E0303`. Nu există un al doilea cuvânt pentru
  nul.
- Listă: `[1, 2, 3]`.
- Map: `{ "a": 1, b: 2 }` — cheile identificator sunt string-uri; cheile
  calculate se scriu între paranteze: `{ (k): v }`.
- Clasă: `Point(x: 1, y: 2)`.

### 5.3 Reguli de tipare

🟡 **PROPUS** — tipare opțională, verificată la încărcare.

- Adnotările de tip sunt opționale.
- Unde există, sunt verificate **înainte de execuție**, nu la runtime.
- Fără adnotare, valoarea are tipul dinamic al valorii curente.
- Nicio conversie implicită. `1 + 1.0` este eroare `E0205`.
- Fără truthiness: `if` cere `bool`, `&&`/`||` cer `bool`.
- `==` compară valori de același tip; tipuri diferite → `false` pentru
  `nil`-uri și eroare `E0203` în restul cazurilor.

### 5.4 Semantica de val

- `class`-urile sunt **valori**, ca struct-urile din C: atribuirea copiază.
- `string`, `list`, `map` sunt **referințe gestionate de runtime**, pentru că
  au dimensiune variabilă. Copierea lor copiază referința, nu conținutul.
- Când vrei indirecție la o valoare de tip `class`, o ceri explicit: `ref Point`.

Această distincție este vizibilă în tipare: `Point` vs `ref Point`, nu ascunsă.

---

## 6. Gramatică

✅ DECIS ca formă generală (stil C cu acolade); 🟡 detaliile de mai jos.

Notație: EBNF, `{ x }` = zero sau mai multe, `[ x ]` = opțional.

### 6.1 Program

```ebnf
program     ::= { useDecl } { stmt } EOF

stmt        ::= decl | ctrlStmt | simpleStmt | block | rawStmt

decl        ::= constDecl | valDecl | varDecl | funcDecl
              | classDecl | enumDecl | interfaceDecl
              | externDecl | nativeDecl

ctrlStmt    ::= ifStmt | whileStmt | forStmt | matchStmt | tryStmt
              | repeatStmt | waitStmt

simpleStmt  ::= assignStmt | exprStmt | returnStmt
              | breakStmt | continueStmt | throwStmt

block       ::= "{" { stmt } "}"
rawStmt     ::= "raw" block
exprStmt    ::= expr
```

`use` apare doar la începutul fișierului, înaintea oricărui alt statement.
Restul declarațiilor pot apărea oriunde în interiorul unui bloc.

Statement-urile la nivel de top sunt permise: un script poate avea cod direct,
nu doar declarații.

### 6.2 Declarații

```ebnf
useDecl     ::= "use" path [ "as" IDENT ]
path        ::= IDENT { "::" IDENT } [ "::" "*" ]

constDecl   ::= "const" IDENT ":" type "=" constExpr
valDecl     ::= "val" IDENT [ ":" type ] "=" expr
varDecl     ::= "var" IDENT [ ":" type ] "=" expr

funcDecl    ::= [ "pub" ] ( "func" | "fn" ) IDENT "(" [ params ] ")" [ ":" type ] funcBody
funcBody    ::= block | "=" expr
params      ::= param { "," param } [ "," ]
param       ::= IDENT ":" type

classDecl   ::= [ "pub" ] { annotation } "class" IDENT [ "from" ifaceList ] "{" { classItem } "}"
ifaceList   ::= IDENT { "," IDENT }
annotation  ::= "@repr(C)" | "@device" | "@volatile"
              | "@endian(" ( "big" | "little" ) ")"
classItem   ::= field | method
field       ::= IDENT ":" type
method      ::= [ "pub" ] ( "func" | "fn" ) IDENT "(" [ params ] ")" [ ":" type ] funcBody

interfaceDecl ::= [ "pub" ] "interface" IDENT "{" { methodSig } "}"
methodSig     ::= ( "func" | "fn" ) IDENT "(" [ params ] ")" [ ":" type ]

enumDecl    ::= [ "pub" ] "enum" IDENT ( enumInt | enumTag )
enumInt     ::= ":" type "{" { variantInt } "}"
variantInt  ::= IDENT [ "=" constExpr ]
enumTag     ::= "{" { variantTag } "}"
variantTag  ::= IDENT [ "(" [ type { "," type } ] ")" ]

constExpr   ::= expr
```

`externDecl` și `nativeDecl` sunt definite în §15.2 și §15.3.

`constExpr` este o expresie obișnuită, cu restricții semantice: fără apeluri de
host, fără alocare, fără acces la memorie externă. Este evaluată la build.

Reguli:

- `val` → binding imutabil. `var` → binding mutabil.
- `const` → expresie de constantă, evaluată la încărcare.
- Inițializarea este **obligatorie** la declarare. Nu există zero values.
- `self` este implicit în metode; nu se declară în listă de parametri.
- Metodele stau în corpul `class`, nu într-un bloc `impl` separat.
- `func(x) = e` este corp-expresie; `func(x) { ... }` este corp-bloc. Ambele
  sunt acceptate oriunde se cere o funcție, inclusiv pentru lambda.
- `fn` este un **alias acceptat** pentru `func`, în orice poziție: declarație,
  metodă în `class`, lambda. Forma canonică rămâne `func`, iar `cube fmt`
  rescrie orice `fn` în `func`. Mesajele de eroare folosesc `func`.
- Nu există moștenire. `class` = date + funcții, cu semantică de val.

### 6.3 Clase

O clasă conține câmpuri și funcții. Nu există bloc `impl`, nu există
moștenire, nu există vtable implicit.

```blow
class Ring {
    items: list
    head: usize

    func empty(): Ring = Ring(items: [], head: 0)

    func push(v: u8): bool {
        if self.items.len() >= 64 {
            return false
        }
        self.items.push(v)
        return true
    }

    func len(): usize = self.items.len()
}
```

- Instanțierea folosește sintaxa de apel cu argumente numite:
  `Ring(items: [], head: 0)`.
- `self` este disponibil implicit. Dacă o funcție nu îl folosește, poate fi
  apelată și ca funcție asociată: `Ring.empty()`.
- Mutabilitatea depinde de binding, nu de semnătură: pe un `val`, orice metodă
  care modifică `self` este eroare `E0207`; pe un `var`, este permisă.
- Metodele unui tip stau în același chunk cu tipul. Nu se pot adăuga metode
  pe un tip definit în alt cube.

### 6.4 Enums

✅ **DECIS** — două forme, ambele cu cost zero.

Forma 1, C-compatibilă, cu tip de bază obligatoriu:

```blow
enum State: u8 {
    Idle
    Running
    Fault = 0xFF
}
```

Forma 2, tagged union, fără tip de bază, cu cel puțin o variantă cu payload:

```blow
enum Event {
    Tick(u32)
    PinChange(u8, bool)
    Fault(u16)
}
```

Dezambiguizare: prezența lui `:` după nume selectează forma 1; absența lui
selectează forma 2. Parserul decide cu un singur token de lookahead.

Variantele sunt separate prin newline, ca orice altă declarație. Virgulele
apar doar în liste de tipuri și valori.

Layout pentru forma 2: discriminant + payload maxim, aliniat; `size_of`
cunoscut static.

### 6.5 Control

```ebnf
ifStmt      ::= "if" expr block [ "else" ( ifStmt | block ) ]
whileStmt   ::= "while" expr block
forStmt     ::= "for" IDENT [ "," IDENT ] "in" expr block
repeatStmt  ::= "repeat" block "until" expr
waitStmt    ::= "wait" "until" expr
matchStmt   ::= "match" expr "{" { matchArm } "}"
matchArm    ::= pattern block
tryStmt     ::= "try" block "catch" IDENT block
returnStmt  ::= "return" [ expr ]
breakStmt   ::= "break"
continueStmt::= "continue"
throwStmt   ::= "throw" expr

pattern     ::= "_"
              | literal
              | IDENT
              | IDENT "(" [ pattern { "," pattern } ] ")"
```

Brațele lui `match` sunt blocuri, ca orice alt bloc din limbaj. Nu există
`=>` și nu există virgule între brațe.

Observații:

- `else` acceptă fie un bloc, fie un alt `if`. Astfel `else if` produce lanțuri
  fără un cuvânt-cheie separat; formatorul păstrează forma plată.
- Acoradele obligatorii elimină problema „dangling else”: un `else` aparține
  întotdeauna blocului pe care îl urmează.
- `repeat` verifică condiția la sfârșit, deci corpul rulează cel puțin o dată.
- `wait until` nu este buclă: suspendă task-ul până când expresia devine
  adevărată (vezi §7.10).

`match` pe enum este verificat pentru **exhaustivitate** la încărcare
(`E0206`). `_` acoperă restul.

`for … in` iterează `list`, `map` (ca perechi cheie/valoare, ordine de
inserție) sau interval `a..b` / `a..=b`.

### 6.6 Expresii

```ebnf
expr        ::= rangeExpr
rangeExpr   ::= orExpr [ ( ".." | "..=" ) orExpr ]
orExpr      ::= andExpr { "||" andExpr }
andExpr     ::= cmpExpr { "&&" cmpExpr }
cmpExpr     ::= bitorExpr { cmpOp bitorExpr }
bitorExpr   ::= bitxorExpr { "|" bitxorExpr }
bitxorExpr  ::= bitandExpr { "^" bitandExpr }
bitandExpr  ::= shiftExpr { "&" shiftExpr }
shiftExpr   ::= addExpr { ( "<<" | ">>" ) addExpr }
addExpr     ::= mulExpr { ( "+" | "-" ) mulExpr }
mulExpr     ::= castExpr { ( "*" | "/" | "%" ) castExpr }
castExpr    ::= unaryExpr { "as" type }
unaryExpr   ::= ( "-" | "!" | "~" | "ref" | "spawn" | "thread" ) unaryExpr | postfixExpr
postfixExpr ::= primary { "." IDENT | "[" expr "]" | "(" [ args ] ")" }

cmpOp       ::= "==" | "!=" | "<" | "<=" | ">" | ">="

primary     ::= literal | "nil" | IDENT | "(" expr ")"
              | funcLiteral
              | "[" [ expr { "," expr } [ "," ] ] "]"
              | mapLit

funcLiteral ::= ( "func" | "fn" ) "(" [ params ] ")" [ ":" type ] funcBody
mapLit      ::= "{" [ mapEntry { "," mapEntry } [ "," ] ] "}"
mapEntry    ::= mapKey ":" expr
mapKey      ::= IDENT | literal | "(" expr ")"
args        ::= arg { "," arg } [ "," ]
arg         ::= [ IDENT ":" ] expr

assignStmt  ::= lvalue assignOp expr
lvalue      ::= IDENT { "." IDENT | "[" expr "]" }
assignOp    ::= "=" | "+=" | "-=" | "*=" | "/=" | "%="
              | "&=" | "|=" | "^=" | "<<=" | ">>=" | "??="
```

Precedența este **cea din Rust**, nu cea din C. Motivul: `a & b == c` în C
înseamnă `a & (b == c)`, ceea ce e o sursă clasică de bug-uri. Aici
operatorii pe biți leagă mai strâns decât comparațiile.

Observații:

- **Nu există `&` și `*` ca operatori de pointeri.** Adresa se ia cu `ref x`;
  citirea și scrierea printr-un pointer scalar se fac cu `p.read()` și
  `p.write(v)`. Câmpurile unui pointer la clasă se accesează direct: `p.field`.
- **Nu există literali de clasă cu acolade.** Instanțierea este un apel cu
  argumente numite: `Point(x: 1, y: 2)`. Asta elimină complet ambiguitatea
  `if x { }` — un `{` după o condiție este mereu un bloc.
- **`spawn` este operator prefixat**, nu declarație: `spawn citeste(uart)`.
- **Lambdas** folosesc același cuvânt-cheie ca funcțiile:
  `func(x: i32) = x * x`.

### 6.7 Tipuri

```ebnf
type        ::= "ref" type | "ptr" [ "volatile" ] type | "slice" type | "atom" type | baseType
baseType    ::= "bool" | "string" | "list" | "map" | "any" | "task"
              | "thread" | "Shared" | "channel"
              | intType | floatType | IDENT
intType     ::= "i8" | "i16" | "i32" | "i64"
              | "u8" | "u16" | "u32" | "u64" | "usize"
floatType   ::= "f32" | "f64"
```

`task` este un handle de task, produs de `spawn`. Tipul valorii returnate de
`await` este inferat din funcția spawnată, deci nu se scrie niciodată manual:

```blow
val job = spawn citeste(uart)   // task, cu rezultat string
val cadru = job.await()          // string
```

Intrinsice de layout, disponibile ca forme speciale:

- `size_of(Type)` — dimensiunea în bytes.
- `align_of(Type)` — alinierea.
- `offset_of(Type, field)` — offset-ul unui câmp.

Acestea sunt evaluabile în `constExpr`.

### 6.8 Newline și formă canonică

✅ **DECIS** — fără punct și virgulă.

Un newline termină un statement dacă ultimul token al liniei este:
identificator, literal, `)`, `]`, `}` sau un operator postfix. Altfel, linia
continuă. Regula este deterministă și se aplică identic de lexer.

Consecințe:

- Nu există `;` nicăieri în limbaj.
- Declarațiile, câmpurile și variantele de enum sunt separate prin newline.
- Virgulele apar doar în liste: parametri, argumente, elemente de listă și map.
- Indentarea este de 4 spații, impusă de `cube fmt`.
- Blocurile sunt mereu cu acolade, chiar și pentru un singur statement.

Această secțiune revine asupra deciziei timpurii cu punct și virgulă
obligatoriu. Motivul schimbării: lizibilitatea a devenit cerință de prim rang,
iar regula de mai sus este deterministă fără a fi ambiguă.

### 6.9 Module și `use`

Nu există keyword `mod`. Structura de fișiere este structura de module.

| Fișier | Modul |
|---|---|
| `src/lib.x` | rădăcina cube-ului |
| `src/uart.x` | `uart` |
| `src/net/tcp.x` | `net::tcp` |

Primul segment al unei căi `use` este numele unui cube declarat în `cube.toml`
sau cube-ul curent. Restul segmentelor sunt module.

| Formă | Efect |
|---|---|
| `use hal::uart` | aduce numele `uart` în scope |
| `use hal::uart as serial` | aduce numele sub alt identificator |
| `use hal::*` | aduce toate numele `pub` din `hal` |
| `use hal::net::tcp` | module imbricate |

Reguli:

- `use` este permis doar la nivel de fișier, înaintea oricărei alte declarații.
- `use` aduce doar nume `pub`. Un nume fără `pub` nu poate fi importat.
- Conflict între un nume adus prin `::*` și un nume local: câștigă cel local,
  fără eroare.
- Conflict între două `::*` pentru același nume: eroare la build (`E0213`).
- `cube fmt` sortează declarațiile `use` și le grupează.
- Recomandare: importuri explicite în cubes. `::*` este pentru scripturi scurte
  și REPL, unde rezoluția ne-locală nu costă.

```blow
use hal::uart
use hal::gpio as pin
use core::math::*

func main() {
    uart.init(115200)
    pin.set(5, true)
    print(max(1, 2), min(3, 4))
}
```

---

## 7. Semantica operațiilor

### 7.1 Aritmetică întreagă

✅ **DECIS** — overflow detectat.

- `+ - * / %` pe întregi verifică depășirea; depășirea → `E0304`.
- Operatori de wraparound explicit: `+%`, `-%`, `*%` (de la Rust).
- Împărțire la zero → `E0302`.
- Deplasări cu suma ≥ lățimea tipului → `E0305`.

Motivul: pe un sistem embedded, un overflow tăcut este un bug de control care
se manifestă la ore după testare. Preferăm să oprim execuția.

### 7.2 Aritmetică în virgulă mobilă

- `f32` și `f64` urmează IEEE 754.
- Nicio conversie implicită între întregi și float; se folosește `as`.
- `as` între float și întreg trunchiază spre zero, explicit.
- `NaN` nu este egal cu nimic, inclusiv cu el însuși.

### 7.3 Stringuri

- Imuabile, length-prefixed, fără terminator NUL ca semantică.
- `.len()` → numărul de bytes.
- Indexarea `s[i]` → `u8`.
- `+` între doi `string` → concatenare. Orice alt operand → `E0203`.
- Fără encoding impus; UTF-8 e o convenție a host-ului, nu a limbajului.

### 7.4 Liste și map-uri

#### Indexare

| Expresie | Rezultat |
|---|---|
| `a[i]`, index valid | elementul |
| `a[i]`, index în afara limitelor | `E0301` |
| `a[i] = v`, `i < len` | suprascrie |
| `a[i] = v`, `i >= len` | `E0301`; nu există auto-extindere |
| `m[k]`, cheie existentă | valoarea |
| `m[k]`, cheie lipsă | `nil` |
| `m[k] = v` | inserează sau suprascrie |

O listă crește doar prin `push(v)`. Nu există `a[] = v` ca în PHP.

Asimetria dintre listă și map este intenționată: lista e densă, deci un index
în afara limitelor este eroare; map-ul este rar, deci o cheie lipsă este `nil`.

Cheile de map pot fi `string`, întregi sau `bool`. Orice alt tip → `E0203`.

#### Acces cu punct

`m.name` este echivalent cu `m["name"]`.

- Numele metodelor sunt **rezervate** pe map-uri: `get`, `has`, `delete`,
  `clear`, `keys`, `values`, `entries`, `each`, `len`, `is_empty`, `merge`,
  `copy`. Pentru o cheie cu același nume se folosește `m["get"]`.
- Pe `class`, `p.x` este câmpul declarat, nu o cheie.
- Pe `any`, accesul este generic: VM-ul verifică la runtime dacă valoarea este
  map sau clasă.
- O cheie inexistentă citită cu punct întoarce `nil`, ca `m[k]`. Consecința
  acceptată este că un typo într-un map nu produce eroare. Pentru structuri cu
  schemă fixă se folosește `class`, unde typo-ul este `E0208`.

#### Metode pe `list`

| Metodă | Efect |
|---|---|
| `push(v)` | adaugă la final |
| `pop()` | scoate ultimul element |
| `insert(i, v)` | inserează la poziția `i` |
| `remove_at(i)` | șterge elementul de la `i` |
| `len()` / `is_empty()` | dimensiune |
| `contains(v)` / `index_of(v)` | căutare |
| `slice(from, to)` | sub-listă nouă |
| `concat(other)` sau `a + b` | listă nouă; originalele rămân neatinse |
| `reverse()` / `sort()` / `sort_by(f)` | ordonare |
| `map(f)` / `filter(f)` / `fold(init, f)` | transformări funcționale |
| `join(sep)` | string |
| `copy()` | copie independentă |
| `list.filled(n, v)` | listă de `n` elemente |
| `list.grid(dims, v)` | matrice N-dimensională, cu dimensiuni independente |

```blow
val nums = [1, 2, 3, 4]
val evens = nums.filter(func(x) = x % 2 == 0)
print(evens.join(","))
```

#### Metode pe `map`

| Metodă | Efect |
|---|---|
| `get(k, default?)` | valoarea sau `default` (implicit `nil`) |
| `has(k)` | `true` dacă cheia există |
| `delete(k)` | șterge cheia |
| `clear()` | golește map-ul, păstrează obiectul |
| `keys()` / `values()` / `entries()` | în ordinea inserției |
| `each(f)` | iterează cu `f(cheie, valoare)` |
| `len()` / `is_empty()` | dimensiune |
| `merge(other)` | map nou |
| `copy()` | copie independentă |

`for` rămâne forma canonică de iterare; `each` este pentru lanțuri de apeluri.

#### Construcție și multidimensional

```blow
val grid = [
    [1, 2, 3]
    [4, 5, 6]
]

var cube = list.grid([3, 4, 5], 0)
cube[1][2][3] = 7
```

`list.filled(3, [])` ar pune aceeași listă de trei ori, o capcană clasică.
Pentru matrice se folosește `list.grid(dims, v)`, care creează dimensiuni
independente.

#### Memorie

- Creșterea unei liste dublează capacitatea. Pe profilul MCU, prealocați cu
  `list.filled(n, v)`.
- Un element este `BlowfishValue` (16 bytes). O listă de 256 de `u8` ocupă
  aproximativ 4 KiB, nu 256 bytes. Pentru buffere brute se folosește `slice u8`
  peste memoria acordată de host.
- Listele omogene se specializează la opcode-uri tipizate; cele amestecate cad
  pe opcode-uri generice.
- Depășirea capacității maxime în profilul MCU → `E0310`.

### 7.5 Clase și metode

- Atribuirea copiază valoarea: `class` are semantică de val, ca `struct` în C.
- Comparația `==` între instanțe compară câmp cu câmp (doar dacă toate
  câmpurile sunt comparabile; altfel `E0203`).
- `self` este implicit. Nu există `mut` în semnătură: o metodă poate modifica
  `self` dacă binding-ul pe care e apelată este `var`. Pe un `val`, orice
  metodă care scrie în `self` produce `E0207`.
- O funcție din corpul clasei care nu folosește `self` poate fi apelată și
  asociat: `Ring.empty()`.
- `@repr(C)` garantează layout-ul ABI al unui `struct` C echivalent.
- `@device` marchează toate accesele la câmpuri ca volatile.
- Fără moștenire, fără vtable implicit.
- `p.to_map()` întoarce un map-copie cu numele câmpurilor ca chei. Este o
  copie-snapshot, nu o vedere: modificarea map-ului nu atinge obiectul.
- Nu există acces dinamic la câmpuri (`p["x"]`). Pentru asta se folosește
  `to_map()`, ca verificarea câmpurilor declarate să rămână intactă.

### 7.6 Pointeri

Un pointer este o valoare grasă: `(regiune, generație, offset)`, nu o adresă
brută. Adresa numerică nu apare niciodată într-o valoare vizibilă scriptului.

- `p.field` auto-dereferențiază: `regs.status`.
- `p.read()` citește valoarea dintr-un pointer către scalar; `p.write(v)` o
  scrie. Ambele cer context `raw`.
- `ref x` produce un `ptr T` către o variabilă. Valabilitatea este lexicală:
  pointerul nu poate fi stocat într-o variabilă care trăiește mai mult decât
  ținta. Verificat la build (`E0212`).
- Aritmetica este scalată cu `size_of(T)`: `p + 1` avansează cu un element.
- `p + n` în afara regiunii → `E0211` la build dacă offset-ul e constant,
  `E0307` la runtime altfel.
- `p - q` între pointeri din aceeași regiune → `i64`, număr de elemente.
- Comparația este permisă doar între pointeri din aceeași regiune.
- `p == nil` este singurul test de nul. Nu există truthiness pe pointeri.
- Un pointer **nu poate fi fabricat dintr-un întreg**. Singurele surse sunt
  `ref x`, un grant de la host, sau un câmp al unui pointer existent.

### 7.7 `raw`

Dereferențierea unui `ptr` este permisă doar în context `raw`:

```blow
raw {
    val status = regs.status
    regs.data = value
}
```

| Operație | Cere `raw` | Motiv |
|---|---|---|
| citire/scriere prin `ptr` | da | acces la memorie din afara VM-ului |
| acces `volatile` | da | efecte observabile în afara VM-ului |
| conversie între tipuri de pointeri | da | reinterpretare de layout |
| acces nealiniat | da | poate faulta pe țintă |
| `at_unchecked(n)` | da | elimină un bounds check dovedit manual |

În afara `raw`, compilatorul respinge operația cu `E0210`. Motivația nu e
birocratică: suprafața de audit devine `grep -n 'raw {'`, iar codul care nu
atinge hardware nu poate atinge hardware din greșeală.

**`raw` nu dezactivează verificările.** Bounds, aliniere și generație se
verifică în continuare. `raw` doar cere ca intenția să fie explicită.
Altfel am avea UB, iar tot modelul de memorie ar fi decor.

### 7.8 `slice T`

`slice T` este o vedere zero-copy peste memorie acordată de host: pereche
`(ptr T, usize)`.

- Se obține de la host prin `blow_make_slice`, sau prin cast dintr-un `ptr T`
  în `raw`.
- `s.len()` → numărul de elemente.
- `s[i]` → elementul `i`; index în afara limitelor → `E0301`.
- `s[i] = v` → scriere; cere `raw`, ca orice acces la memorie externă.
- `s.sub(from, to)` → sub-slice, fără copiere.
- `s as ptr T` → pointer la primul element, doar în `raw`.
- Verificarea de bounds folosește lungimea slice-ului, nu a regiunii, deci este
  mai strictă și poate fi hoist-uită din bucle.

```blow
func checksum(frame: slice u8): u16 {
    var sum: u16 = 0
    raw {
        for i in 0..frame.len() {
            sum = sum + frame[i] as u16
        }
    }
    return sum
}
```

Reprezentare: 12 bytes pe 32 de biți (`ptr` 8 + `len` 4). Un slice `nil` are
lungime 0 și pointer `nil`.

### 7.9 Output: `print`, `write`, `str`

`print` nu scrie implicit nicăieri. Host-ul injectează un sink prin
`BlowfishConfig.output`. Fără sink, apelul produce `E0502`.

| Funcție | Comportament |
|---|---|
| `print(...)` | argumentele separate printr-un spațiu, newline la final |
| `write(...)` | la fel, fără newline |
| `str(x)` | reprezentarea textuală a unei valori |

- `print()` fără argumente scrie doar newline.
- `print` întoarce `nil`.
- `nil` se tipărește ca `nil`, `true`/`false` ca `true`/`false`, string-urile
  brute fără ghilimele, listele ca `[...]`, map-urile ca `{...}`.
- `str` și `print` folosesc **același** formatter. Nu există două reprezentări
  textuale ale aceleiași valori.
- Formatarea `f64` este delegată host-ului prin `format_float`. Fără el, sau în
  build `BLOW_NO_FLOAT`, nu există float de formatat.
- `BLOW_NO_PRINT` elimină complet `print`, `write` și `str` din build.
- Sunt builtin-uri rezervate; nu pot fi redefinite.

Separatorul de un spațiu compensează absența interpolării de string-uri:
`print("pin =", pin)`.

`print` nu afectează contorul de instrucțiuni, deci nu strică determinismul, dar
poate domina timpul real. Niciun workload din `BENCHMARKS.md` nu tipărește în
buclă.

### 7.10 `repeat`, `until` și `wait until`

#### `repeat { } until cond`

Buclă cu test la sfârșit. Corpul rulează cel puțin o dată, apoi se repetă
cât timp condiția este falsă.

```blow
var attempts = 0

repeat {
    attempts += 1
    val ok = try_connect()
} until ok or attempts >= 3

print("încercări:", attempts)
```

- Echivalent cu `{ corp } while not cond`, dar fără să duplici condiția.
- `break` și `continue` funcționează ca în orice buclă.
- Condiția este evaluată după fiecare execuție a corpului, inclusiv după prima.
- Nu există forma inversată `until cond { } repeat`. O singură ordine.

#### `wait until cond`

Nu este buclă. Suspendă task-ul curent până când expresia devine adevărată,
fără să consume CPU și fără să blocheze alte task-uri.

```blow
wait until queue.len() > 0
val item = queue.pop()
```

- Validă doar în task-uri cooperative (`spawn`) și în task-ul principal.
  Într-un `thread` produce `E0804`, pentru că ar bloca firul întreg.
- Condiția trebuie să fie o expresie fără efecte secundare. Apelurile de
  funcții cu efecte lăsate în condiție sunt respinse la build (`E0203`).
- Schedulerul re-evaluează condiția la fiecare trecere, în ordine deterministă.
- Deadline-ul host-ului (`limits.deadline_ms`) se aplică și așteptării; la
  depășire → `E0403`.
- Un `wait until` cu condiție mereu falsă este deadlock și se termină prin
  deadline, nu prin blocarea VM-ului.

Diferența față de `while`:

| | `while not cond { }` | `wait until cond` |
|---|---|---|
| consum CPU | da, buclă activă | nu, task suspendat |
| blochează alte task-uri | nu, dacă face `yield()` | nu |
| folosit în afara task-urilor | da | nu |

### 7.11 Builtin-uri

Builtin-urile sunt rezervate: nu pot fi redefinite și nu pot fi umbrite.

| Nume | Formă | Semnificație |
|---|---|---|
| `print(...)` | funcție | output cu newline, prin sink-ul host-ului (§7.9) |
| `write(...)` | funcție | output fără newline |
| `str(x)` | funcție | reprezentarea textuală, același formatter ca `print` |
| `yield()` | funcție | cedează controlul schedulerului cooperativ |
| `channel(cap: n)` | constructor | canal FIFO cu capacitate fixă (§4.8) |
| `Shared(v)` | constructor | celulă de stare partajată (§4.8) |
| `atom(v)` | constructor | valoare atomică cu ordering explicit (§4.8) |
| `list.filled(n, v)` | constructor | listă de `n` elemente |
| `list.grid(dims, v)` | constructor | matrice N-dimensională |
| `size_of(T)` | formă specială | dimensiunea în bytes, evaluabilă la build |
| `align_of(T)` | formă specială | alinierea |
| `offset_of(T, field)` | formă specială | offset-ul unui câmp |
| `Error(code: s, message: s)` | clasă builtin | eroarea canonică pentru `throw` |

`Error` are două câmpuri:

```blow
class Error {
    code: string
    message: string
}
```

`throw` acceptă orice valoare, dar dacă valoarea nu este un `Error`, VM-ul o
împachetează într-unul cu `code = "non_error"` și `message = str(valoare)`.
Astfel `catch e` garantează mereu că `e.code` și `e.message` există.

### 7.12 Interfețe

O interfață este un set de semnături, fără stare.

```blow
interface Drawable {
    func draw(surface: ref Surface)
    func bounds(): Rect
}

class Sprite from Drawable {
    x: f32
    y: f32
    tex: Texture

    func draw(surface: ref Surface) {
        surface.blit(self.tex, self.x, self.y)
    }

    func bounds(): Rect = Rect(x: self.x, y: self.y, w: 32.0, h: 32.0)
}
```

- O clasă poate implementa mai multe interfețe: `class X from A, B`.
- Toate metodele declarate trebuie implementate, cu semnătură identică.
  Lipsește vreuna → `E0214`.
- `from` acceptă doar interfețe. `class A from B` unde `B` este clasă → `E0215`.
- Interfețele nu au câmpuri și nu pot fi instanțiate.
- Nu există moștenire de stare între clase. Compoziția rămâne singurul mod de a
  refolosi implementare.

#### Valori de tip interfață

Un `Drawable` este o **referință**, nu o valoare copiabilă:

```blow
val d: Drawable = sprite     // împachetează valoarea în heap
```

- Împachetarea are loc o singură dată, la conversia clasei în interfață.
- `d.draw(s)` este dispatch virtual: o indirecție, cost fix.
- `d` poate fi `nil`; apelul pe `nil` → `E0303`.
- Interfața expune doar metodele declarate, nu și câmpurile clasei.
- Împachetarea alocă din heap. În bucle strânse, ține referința, nu reconversi
  la fiecare iterație.

---

## 8. Erori

### 8.1 Două straturi

✅ **DECIS**

| Strat | Mecanism |
|---|---|
| Script | `try` / `catch`, `throw` |
| Graniță C | `BlowfishStatus` + `blow_last_error` |

Excepțiile nu traversează niciodată granița C. Fiecare apel de host returnează
un status; VM-ul transformă statusul în excepție doar dacă scriptul a cerut-o
explicit printr-un wrapper.

### 8.2 Tabel de coduri

| Cod | Semnificație |
|---|---|
| `E0001` | token invalid |
| `E0101` | token neașteptat |
| `E0102` | construct așteptat (cu detaliu) |
| `E0110` | bloc neînchis |
| `E0201` | variabilă nedefinită |
| `E0202` | funcție nedefinită |
| `E0203` | tip incompatibil |
| `E0204` | aritate greșită |
| `E0205` | conversie implicită interzisă |
| `E0206` | `match` neexhaustiv |
| `E0207` | atribuire către binding imutabil |
| `E0208` | câmp inexistent |
| `E0209` | declarație duplicată în același scope |
| `E0216` | valoare care nu poate fi apelată |
| `E0217` | tip necunoscut sau nume care nu este tip |
| `E0218` | metodă inexistentă pe tip |
| `E0301` | index în afara limitelor |
| `E0302` | împărțire la zero |
| `E0303` | dereferențiere `nil` |
| `E0304` | overflow întreg |
| `E0305` | deplasare invalidă |
| `E0210` | dereferențiere în afara `raw` |
| `E0211` | pointer în afara regiunii (dovedit la build) |
| `E0212` | durată de viață a pointerului depășită |
| `E0213` | nume ambiguu între două glob-importuri |
| `E0214` | metodă de interfață neimplementată |
| `E0215` | `from` folosit cu o clasă în loc de interfață |
| `E0306` | acces nealiniat |
| `E0307` | acces în afara regiunii acordate |
| `E0310` | capacitate maximă de listă depășită (profil MCU) |
| `E0601` | `spawn` indisponibil în acest build |
| `E0602` | limită de task-uri atinsă |
| `E0603` | `await` pe un task anulat |
| `E0604` | deadlock: niciun task runnable |
| `E0605` | `await` pe propriul task |
| `E0606` | canal închis |
| `E0801` | `ref` sau `ptr` traversează granița dintre fire |
| `E0802` | valoare folosită după move |
| `E0803` | `thread` indisponibil pe acest profil sau build |
| `E0804` | `wait until` folosit într-un fir de execuție |
| `E0901` | bloc `native` fără capabilitate declarată în `cube.toml` |
| `E0902` | simbol `extern` nerezolvat la link-editare |
| `E0903` | semnătură incompatibilă între `extern` și simbolul C |
| `E0401` | limită de pași atinsă |
| `E0402` | limită de memorie atinsă |
| `E0403` | deadline depășit |
| `E0404` | adâncime maximă de apel |
| `E0501` | eroare raportată de host |
| `E0502` | capabilitate refuzată |

Codurile sunt stabile și nu se renumerotează niciodată.

### 8.3 Structura diagnosticului

```c
typedef struct {
    const char *code;      // "E0203"
    BlowfishSpan   span;      // linie, coloană, offset, lungime
    const char *message;   // text scurt
    const char *hint;      // sugestie de fix, poate fi NULL
    const char *chunk;     // numele sursei
} BlowfishError;
```

Reprezentare JSON, pentru consum de către unelte și agenți:

```json
{
  "code": "E0203",
  "severity": "error",
  "chunk": "script.x",
  "span": { "line": 12, "col": 5, "offset": 187, "len": 8 },
  "message": "cannot add i32 and f64",
  "hint": "use `as f64` on the left operand"
}
```

---

## 9. Model de memorie — Gills

✅ **DECIS** — subsistemul de memorie se numește **Gills**.

Gills cuprinde: arena internă, regiunile acordate de host, modelul de
pointeri, contorizarea și revocarea. Nu este un garbage collector.

Numele apare doar în documentație și în diagnostice; prefixul din cod rămâne
`blow_`.

Principiul care ține totul împreună: **host-ul este kernelul, scriptul este un
proces fără privilegii.** Scriptul are acces arbitrar la memorie în interiorul
regiunilor acordate de host, și la nimic altceva.

### 9.1 Două modele de memorie

Memoria depinde de profil, pentru că cerințele sunt opuse: un MCU are RAM fixă
și un script care trăiește milisecunde; un server are RAM variabilă și un proces
care trăiește săptămâni.

| Profil | Model | Reset |
|---|---|---|
| MCU | arenă liniară | la `blow_vm_reset` |
| host | **mark-sweep GC** | colectare automată |
| host `--no-gc` | arenă liniară | la `blow_vm_reset` |

#### Arena (MCU și `--no-gc`)

- Obiectele de dimensiune variabilă (`string`, `list`, `map`, closure,
  instanțe `ref`) se alocă liniar din arenă.
- Arena vine de la host: buffer fix pe MCU, `alloc`/`dealloc` pe HOST.
- Nu se eliberează individual. Arena se resetează în bloc, la
  `blow_vm_reset` sau la `blow_vm_free`.
- Toate alocările trec prin `BlowfishAllocator`.

Implicație acceptată: un script care creează obiecte în buclă consumă arenă
până la reset. Pe embedded este corect: scripturile sunt scurte și rulează
într-un buget cunoscut.

#### Mark-sweep (host)

- Fiecare fir are **heap propriu**. Nu există obiecte partajate între heap-uri.
- Colectorul rulează în pași mici între instrucțiuni ale VM-ului, cu un buget
  de timp configurabil (`gc_budget_us`). Nu există pauze lungi.
- Bariere de scriere la stocarea unei referințe într-un obiect vechi.
- Root set: globale, stivele de frame-uri, task-urile vii, handle-urile
  deținute de host.
- `blow_gc_collect(vm)` forțează o colectare completă (utile în teste).
- `blow_gc_stats(vm)` raportează bytes folosiți, bytes colectați, număr de
  cicluri.

#### Regula care ține firele separate

Ca heap-urile să rămână independente, valorile partajate între fire nu pot
conține referințe la heap:

- `Shared` acceptă doar primitive și clase `@repr(C)` (layout fix, fără
  referințe).
- `atom T` acceptă doar primitive.
- Canalele **copiază** containerele în heap-ul destinatarului. Nu se transferă
  referințe.

Astfel nu există pointeri între heap-uri, iar colectorul unui fir nu trebuie să
inspecteze obiectele altui fir.

### 9.2 Regiuni acordate

| Câmp | Semnificație |
|---|---|
| `id` | identificator stabil, alocat de VM |
| `generation` | incrementat la revocare; detectează pointerii stali |
| `base`, `len` | intervalul acoperit |
| `perms` | READ / WRITE / DEVICE |
| `endian` | nativ / big / little |
| `name` | apare în diagnostice |

- Implicit: **zero regiuni**. Un script fără granturi nu poate atinge memorie
  din afara VM-ului.
- `DEVICE` implică acces volatile și interzice orice caching făcut de VM.
- Regiunile se acordă prin `blow_grant` și se retrag prin `blow_revoke`.
- Numărul maxim de regiuni simultane este o constantă de build (implicit 8 pe
  profilul MCU).

### 9.3 Reprezentarea pointerilor

Un pointer ocupă **8 bytes**, indiferent de tipul țintei:

| Câmp | Biți | Rost |
|---|---|---|
| `region` | 16 | index în tabela de regiuni; arena are indexul 0 |
| `generation` | 16 | incrementează la revocare; detectează pointerii stali |
| `offset` | 32 | offset în bytes față de `base` |

- `nil` = `region: 0xFFFF, generation: 0, offset: 0`. Un singur test: `p == nil`.
- O regiune este limitată la 4 GiB. Suficient pentru embedded, iar pointerul
  rămâne 8 bytes și pe host.
- Tipul țintei nu se stochează: este static, din `ptr T`.

#### `ref` și `ptr`

Au **aceeași reprezentare**. Diferența este la nivel de verificare:

| Tip | Sursă | Ce poate dovedi compilatorul | Cere `raw` |
|---|---|---|---|
| `ref T` | `ref x` (memorie internă) | durata de viață lexicală | nu |
| `ptr T` | grant de host, câmp al altui `ptr` | doar că e într-o regiune vie | da |

Pentru `ref`, verificările pot fi eliminate la build când compilatorul le poate
dovedi. Pentru `ptr`, rămân întotdeauna active.

#### Operații

| Operație | Sintaxă | Verificări |
|---|---|---|
| acces câmp | `uart.status` | bounds, aliniere, generație |
| citire scalar | `p.read()` | idem |
| scriere scalar | `p.write(v)` | idem + permisiune WRITE |
| indexare | `buf[i]` | bounds |
| aritmetică | `p + n`, `p - n` | la dereferențiere |
| diferență | `p - q` | aceeași regiune |
| comparație | `p == q`, `p < q` | aceeași regiune |
| adresă internă | `ref x` | lexical |
| conversie de tip | `p as ptr Frame` | doar în `raw`, aliniere la runtime |

Interzis prin construcție: `ptr` fabricat dintr-un întreg, aritmetică în afara
regiunii, comparație între regiuni diferite, `*`, `/`, `%` pe pointeri.

#### Verificările unui acces

1. `region != 0xFFFF`
2. `region < region_count`
3. `generation == regions[region].generation`
4. `offset + width <= regions[region].len`
5. `offset % align_of(T) == 0`

Pentru scriere se adaugă verificarea `perms & WRITE`. Pentru `@device` sau
`volatile`, accesul folosește opcode-ul volatil.

Costul este de 4–6 instrucțiuni per acces, aproximativ 10–15 cicluri pe
Cortex-M0. Se reduce prin: baza regiunii ținută într-un registru al VM-ului,
hoisting în afara buclelor, eliminare la build când offset-ul și alinierea sunt
dovedite, și `at_unchecked(n)` explicit în `raw`.

#### Modificatorul `volatile`

`ptr volatile T` forțează accesul volatil pe orice citire sau scriere prin acel
pointer. Pentru o clasă `@device`, modificatorul este implicit.

#### Granița cu C

Host-ul nu are voie să creadă pe cuvânt un pointer venit din script:

```c
void *addr; size_t len;
if (blow_ptr_resolve(vm, value, &addr, &len) != BLOW_OK) {
    return BLOW_ERR_RUNTIME;
}
```

`blow_ptr_resolve` aplică aceleași cinci verificări. Un pointer către o regiune
revocată devine `BLOW_ERR_RUNTIME`, nu segfault.

### 9.4 `raw` și ce nu schimbă el

Sintaxa și lista de operații sunt în §7.7. Regula de verificare:

- Dereferențierea în afara unui bloc `raw` → `E0210`, la build.
- `raw` **nu** dezactivează bounds check, aliniere sau verificarea generației.
  Verificările rămân active, pentru că ele sunt garanția de „fără UB”. `raw`
  cere doar ca intenția să fie explicită și auditabilă.

### 9.5 Volatile și bariere

- `@device` pe o class → toate accesele la câmpuri sunt volatile.
- `@volatile` pe câmp → doar acel câmp.
- Opcode-uri dedicate (`u32_load_vol`, `u32_store_vol`); VM-ul accesează prin
  calificator `volatile` în C, ca host-ul să nu poată optimiza accesul.
- `fence()`, `fence_acquire()`, `fence_release()`.
- Compilatorul nu reordonează accese volatile între ele, nici în jurul unui
  fence. Barierele se traduc prin macro-uri de platformă (`BLOW_BARRIER_FULL`
  etc.) definite în adaptorul de portare.

### 9.6 Aliniere și lățime

- Dereferențierea cere alinierea naturală a tipului țintă; altfel `E0306`.
- `read_unaligned` / `write_unaligned` sunt disponibile în `raw`, pentru
  formate packed.
- Lățimea accesului trebuie să corespundă tipului: `ptr u32` produce acces de
  4 bytes, nu de 1 sau 8.

### 9.7 Biți

Bitfields în stil C sunt **interzise**: layout-ul lor este definit de
implementare și variază între compilatoare. În locul lor, metode pe întregi:

```blow
var ctrl = regs.ctrl
ctrl = ctrl.with_bits(0, 2, mode)     // scrie 2 biți la offset 0
val mode = ctrl.bits(0, 2)            // citește 2 biți
```

Când `offset` și `width` sunt constante — adică aproape mereu — masca și
shift-ul se pliază la build, iar bytecode-ul rezultat este identic cu cel scris
manual în C.

### 9.8 Endianness

- Endianness-ul țintei vine din configurație; accesul multi-byte îl respectă.
- `@endian(big)` pe o class → toate câmpurile se citesc și se scriu
  big-endian.
- Metode explicite: `x.swap_bytes()`, `x.to_be()`, `x.to_le()`.

### 9.9 DMA și buffere externe

- Host-ul acordă un buffer ca regiune `READ | WRITE | DEVICE`; scriptul
  primește `ptr u8` și lungimea.
- VM-ul **nu atinge cache-urile**. Mentenanța de cache (clean/invalidate) este
  responsabilitatea host-ului, prin callback-uri.
- Orice buffer DMA se tratează ca volatile, cu `fence()` înainte și după.
- Fără asta, pe ținte cu cache (Cortex-M7), datele citite sunt stale. Este un
  bug clasic, iar documentația trebuie să-l numească explicit.

### 9.10 Revocare și pointeri stali

- `blow_revoke` incrementează generația regiunii.
- Orice pointer cu generație veche produce `E0502` la acces, nu comportament
  nedefinit.
- Un grant poate fi acordat pe durata unui apel și retras la întoarcere; orice
  pointer scăpat mai departe devine detectabil, nu periculos.

### 9.11 Costul verificărilor

- Fiecare acces prin pointer are un bounds check (regiune + offset) și un
  check de aliniere.
- Verificarea la build elimină check-ul când offset-ul este constant și în
  interiorul regiunii cunoscute la build.
- Buclele cu invariant cunoscut hoist-uiesc verificarea în afara buclei.
- `at_unchecked(n)` este escape hatch-ul explicit, doar în `raw`.
- Workload-ul `mmio_sim` din `BENCHMARKS.md` măsoară exact acest cost.

### 9.12 Ce garantăm

| Garanție | Mecanism |
|---|---|
| fără comportament nedefinit în codul Blowfish | orice acces e validat contra unei regiuni vii; `native` este excepția declarată |
| fără acces în afara granturilor | pointerii nu pot fi fabricați din întregi |
| fără pointeri dangling | generații per regiune |
| layout compatibil C | `@repr(C)` |
| cost previzibil | frame fix, arenă fără GC, fără caching ascuns |

---

## 10. API de embedding

🟡 **PROPUS** — schiță, de rafinat la implementare.

```c
#ifndef BLOW_H
#define BLOW_H

#include <stddef.h>
#include <stdint.h>

typedef struct BlowfishVM BlowfishVM;
typedef struct BlowfishValue BlowfishValue;

typedef enum {
    BLOW_OK = 0,
    BLOW_ERR_LOAD,      // eroare lexicală, sintactică sau de verificare
    BLOW_ERR_RUNTIME,   // excepție neprinsă
    BLOW_ERR_LIMIT,     // buget depășit
    BLOW_ERR_HOST,      // funcție de host a eșuat
    BLOW_ERR_NOMEM
} BlowfishStatus;

typedef struct {
    void *(*alloc)(void *ud, size_t size, size_t align);
    void  (*dealloc)(void *ud, void *ptr, size_t size);
    void   *ud;
    void   *arena;          // buffer fix; alternativă la alloc (MCU)
    size_t  arena_size;
    struct {
        uint64_t max_steps;
        size_t   max_bytes;
        uint32_t deadline_ms;   // 0 = fără deadline
        uint16_t max_depth;
    } limits;
} BlowfishConfig;

typedef BlowfishStatus (*BlowfishNativeFn)(
    BlowfishVM *vm, int argc, const BlowfishValue *argv, BlowfishValue *out);

BlowfishVM     *blow_vm_new(const BlowfishConfig *cfg);
void         blow_vm_free(BlowfishVM *vm);
void         blow_vm_reset(BlowfishVM *vm);

BlowfishStatus  blow_register(BlowfishVM *vm, const char *name,
                            BlowfishNativeFn fn, int arity);

BlowfishStatus  blow_run_source(BlowfishVM *vm, const char *src, size_t len,
                              const char *chunkname);
BlowfishStatus  blow_call(BlowfishVM *vm, const char *fn,
                        int argc, const BlowfishValue *argv, BlowfishValue *out);

const BlowfishError *blow_last_error(BlowfishVM *vm);
int          blow_error_json(BlowfishVM *vm, char *buf, size_t cap);

// ── Gills: regiuni de memorie acordate scriptului ─────────────────────
typedef uint32_t BlowfishGrantId;

typedef enum {
    BLOW_PERM_READ   = 1u << 0,
    BLOW_PERM_WRITE  = 1u << 1,
    BLOW_PERM_DEVICE = 1u << 2
} BlowfishPerm;

typedef enum {
    BLOW_ENDIAN_NATIVE,
    BLOW_ENDIAN_BIG,
    BLOW_ENDIAN_LITTLE
} BlowfishEndian;

typedef struct {
    const char  *name;
    void        *base;
    size_t       len;
    uint32_t     perms;      // combinație de BlowfishPerm
    BlowfishEndian  endian;
} BlowfishGrant;

BlowfishGrantId blow_grant(BlowfishVM *vm, const BlowfishGrant *g);
void         blow_revoke(BlowfishVM *vm, BlowfishGrantId id);

// Vizualizări zero-copy peste memoria acordată
BlowfishStatus blow_make_slice(BlowfishVM *vm, BlowfishGrantId id,
                             size_t offset, size_t count, BlowfishValue *out);
BlowfishStatus blow_ptr_resolve(BlowfishVM *vm, BlowfishValue v,
                              void **addr, size_t *len);

// ── Output: sink injectat de host (câmp al BlowfishConfig) ────────────────
typedef struct {
    void (*write)(void *ud, const char *s, size_t len);
    bool (*format_float)(double v, char *buf, size_t cap);
    void *ud;
} BlowfishOutput;

// Introspecție: ce poate face scriptul, fără să ghicească
typedef struct {
    const char   *name;
    int           arity;
    const char   *signature;   // "func gpio_write(pin: u8, val: u8)"
} BlowfishFnInfo;

int          blow_list_functions(BlowfishVM *vm, BlowfishFnInfo *out, int max);
int          blow_list_globals(BlowfishVM *vm, BlowfishFnInfo *out, int max);

#endif
```

Reguli de contract:

- VM-ul nu apelează niciodată `abort`, nu scrie pe stdout, nu deschide
  fișiere.
- Nicio funcție nu alocă fără să treacă prin `BlowfishConfig`.
- Toate funcțiile întorc `BlowfishStatus`; niciuna nu întoarce valori prin
  excepții C.
- `blow_last_error` întoarce un pointer valid până la următorul apel pe VM.
- Un script nu poate fabrica pointeri din întregi. Singura sursă de memorie
  exterioară este `blow_grant`; fără granturi, scriptul nu atinge nimic din
  afara VM-ului.

---

## 11. Conformanță

🟡 **PROPUS**

Suite de teste executabile, fără dependențe:

```
tests/lang/001-arithmetic.x
tests/lang/001-arithmetic.expect
tests/lang/002-enums.x
tests/lang/002-enums.expect
tests/errors/E0203-add-mixed.x
tests/errors/E0203-add-mixed.expect   # conține "E0203"
```

Convenție: liniile `//! expect: <text>` din `.x` descriu output-ul așteptat,
ca testul și exemplul să fie același artefact. Un fișier `.expect` poate
conține fie output, fie un cod de eroare.

Aceleași fișiere pot fi date ca context unui model, ca să învețe limbajul din
exemple verificate, nu din presupuneri.

---

## 12. Jurnal de decizii

| # | Decizie | Status | Motiv |
|---|---|---|---|
| 001 | Numele limbajului: **Blowfish**, binar `blow` | ✅ | redenumit din Neura (decizia 091); riscurile de nume acceptate conștient |
| 002 | Limbaj de scripting embedded, implementat în **C11** | ✅ | cerință de proiect |
| 003 | ~~Interpretor tree-walking în v0.1~~ | ↩ | înlocuit de decizia 021 |
| 004 | Memorie prin **arenă**, fără GC în v0.1 | ✅ | determinism, fezabilitate pe MCU |
| 005 | Sintaxă **stil C cu acolade** | ✅ | familiaritate, parser simplu |
| 006 | **C + Rust + Go + PHP pe straturi** | ✅ | fiecare părinte autoritar pe un singur strat |
| 007 | **Enums în două forme** + `match` exhaustiv | ✅ | C-compatibil + sum types cu cost zero |
| 008 | ~~`struct` + `impl`~~ | ↩ | înlocuit de 033 |
| 009 | **Două profile**, MCU ca referință | ✅ | constrângerea MCU forțează decizii bune |
| 010 | Tipare opțională, verificată la încărcare | ✅ | erori pe device, nu în bucla de control |
| 011 | Excepții în script, **status codes la FFI** | ✅ | straturi diferite, părinți diferiți |
| 012 | ~~`let` imutabil, `var` mutabil~~ | ↩ | înlocuit de 034 |
| 013 | Fără zero values; inițializare obligatorie | ✅ | zero values sunt footgun |
| 014 | `list` și `map` separate | ✅ | array-ul PHP e cea mai mare sursă de bug-uri din PHP |
| 015 | Precedența operatorilor **după Rust** | ✅ | evită capcana `a & b == c` din C |
| 016 | Fără conversii implicite, fără truthiness | ✅ | determinism, cod generabil |
| 017 | ~~Punct și virgulă obligatoriu~~ | ↩ | înlocuit de 038 |
| 018 | Overflow întreg **detectat**, wraparound explicit | ✅ | bug-urile tăcute pe embedded sunt cele mai scumpe |
| 019 | `map` ordonat după inserție | ✅ | de la PHP; determinism la iterare |
| 020 | `cube fmt` canonic, obligatoriu | ⏸ | de la Go; se implementează după parser |
| 021 | Backend: **bytecode compilat pe host**, VM pe device | ✅ | supersede 003; permite runner fără parser |
| 022 | Runner fără lexer/parser (`BLOW_PROFILE_RUNNER`) | ✅ | flash economisit, suprafață de atac redusă |
| 023 | Aritmetică de pointeri + acces arbitrar **în regiunile acordate** | ✅ | cerință hardware; securitate prin capabilități |
| 024 | Dereferențiere doar în `raw` | ✅ | suprafață de audit: `grep -n 'raw {'` |
| 025 | `raw` **nu** dezactivează verificările | ✅ | altfel reintroducem UB |
| 026 | Bitfields C interzise; metode pe întregi cu folding | ✅ | layout definit, zero cost |
| 027 | Subsistemul de memorie se numește **Gills** (fost Neuron) | ✅ | redenumit odată cu limbajul, decizia 091 |
| 028 | Pipeline-ul de optimizare se numește **Convolutions** | ✅ | decizie de produs; pass = filter |
| 029 | Pachetele se numesc **cubes**, unealta `cube` | ✅ | analog Cargo; CLI scurt |
| 030 | Fără build scripts în cubes | ✅ | supply chain |
| 031 | Măsurare înainte de optimizare | ✅ | `BENCHMARKS.md` |
| 032 | `func` este singurul cuvânt pentru funcții | ✅ | fără sinonime; o singură formă canonică |
| 033 | `class` înlocuiește `struct` + `impl`; metodele stau în corpul clasei | ✅ | un construct mai puțin |
| 034 | `val` / `var`; `mut fn` eliminat | ✅ | mutația depinde de binding, nu de semnătură |
| 035 | `raw` înlocuiește `unsafe` | ✅ | numele spune ce face |
| 036 | Fără `&` și `*`; `ref x`, `p.read()`, `p.write(v)` | ✅ | fără zgomot de simboluri |
| 037 | Instanțiere cu argumente numite: `Point(x: 1)` | ✅ | elimină ambiguitatea `if x { }` |
| 038 | Fără punct și virgulă; newline termină statement-ul | ✅ | revine asupra deciziei 017; lizibilitate |
| 039 | `nil` singur; `null` eliminat | ✅ | un concept, nu două |
| 040 | `spawn` / `await`: task-uri cooperative, scheduler determinist | ✅ | diferențiator, compatibil cu MCU |
| 041 | `spawn` se implementează în v0.2, sintaxa e rezervată acum | ✅ | nu spargem limbajul mai târziu |
| 042 | Literali de map cu chei identificator: `{ key: v }` | ✅ | lizibilitate, fără ghilimele inutile |
| 043 | Acces cu punct pe map-uri; numele metodelor sunt rezervate | ✅ | ergonomie fără ambiguitate la runtime |
| 044 | Fără tipul `Collection`; map-ul este colecția | ✅ | un singur nume per construct |
| 045 | `clear()` / `values()` / `entries()` în locul lui `destroy()` / `all()` | ✅ | nume care nu mint |
| 046 | `to_map()` explicit pe clase, fără comportament implicit de colecție | ✅ | păstrează verificarea câmpurilor |
| 047 | `??=` înlocuiește auto-vivificarea din PHP | ✅ | comoditate fără magie |
| 048 | `list.grid(dims, v)` pentru matrice N-dimensională | ✅ | dimensiuni independente, fără aliasare |
| 049 | Pointeri grași de 8 bytes `(regiune, generație, offset)` | ✅ | singura formă verificabilă fără UB |
| 050 | `ref` și `ptr`: aceeași reprezentare, verificare diferită | ✅ | zero-cost intern, siguranță extern |
| 051 | `slice T` pentru buffere externe zero-copy | ✅ | bounds pe lungime, nu pe regiune |
| 052 | `volatile` ca modificator de tip | ✅ | registre scalare fără clasă dedicată |
| 053 | `print` / `write` / `str` cu sink injectat; `E0502` fără sink | ✅ | fără I/O implicit |
| 054 | `echo` respins | ✅ | duplicat cu semantică mai slabă |
| 055 | Căi de module cu `::` | ✅ | distincte de accesul cu punct |
| 056 | Modul = fișier, fără keyword `mod` | ✅ | mai puțină configurare |
| 057 | `fn` acceptat ca alias pentru `func`; `cube fmt` emite `func` | ✅ | cerință explicită, formă canonică unică la ieșire |
| 058 | `use path::*` permis, cu reguli de conflict | 🟡 | comoditate; de evitat în cubes |
| 059 | Extensia fișierelor sursă este `.x` | ✅ | decizie de produs, înghețată |
| 060 | `thread` = paralelism real, separat de `spawn` | ✅ | `spawn` rămâne cooperativ și determinist |
| 061 | Programele cu `thread` sunt nedeterministe; `--deterministic` le respinge | ✅ | determinismul devine condiționat, nu eliminat |
| 062 | `ref` și `ptr` nu traversează granița dintre fire | ✅ | fără borrow checker, singura garanție solidă |
| 063 | Stare partajată doar prin `Shared`, `atom` și canale | ✅ | race-free prin construcție |
| 064 | `thread` doar pe ținte cu fire; single-core → `E0803` | ✅ | fără fallback cu semantică diferită |
| 065 | `channel` FIFO bounded, primitiva principală între fire | ✅ | determinism cu un singur consumator |
| 066 | `send` pe plin și `recv` pe gol suspendă, nu pierd și nu consumă CPU | ✅ | backpressure previzibil |
| 067 | Deadlock-ul între fire este limitat de `deadline_ms` al host-ului | ✅ | plasă de siguranță pe device |
| 068 | `select` amânat și marcat nedeterminist | ⏸ | se adaugă doar dacă apare nevoia |
| 069 | `repeat { } until cond` cu test la sfârșit | ✅ | corpul rulează cel puțin o dată |
| 070 | `foreach` respins; `for x in ...` acoperă iterația | ✅ | o singură formă canonică |
| 071 | Forma inversată `until cond { } repeat` respinsă | ✅ | fără putere în plus, doar confuzie |
| 072 | `wait until cond` ca așteptare cooperativă | ✅ | suspendă task-ul fără busy-wait |
| 073 | Etichete pe bucle amânate | ⏸ | se adaugă doar dacă apare nevoia reală |
| 074 | `native c { }` + `extern func` pentru cod C inline | ✅ | refolosirea driverelor vendor, performanță |
| 075 | `native` cere capabilitate explicită și semnătură în registry | ✅ | cod nativ = execuție arbitrară |
| 076 | `--deterministic` respinge `native` | ✅ | C-ul nu poate fi determinist prin construcție |
| 077 | ISR-uri permise în `native c`, fără callback în VM | ✅ | VM-ul nu este reentrant |
| 078 | GC mark-sweep pe host, arenă pe MCU | ✅ | serverele nu pot trăi cu arenă resetabilă |
| 079 | Reactor I/O integrat în scheduler | ✅ | mii de conexiuni pe un fir |
| 080 | Interfețe cu dispatch explicit, fără moștenire de stare | ✅ | polimorfism fără să reintroducem OOP |
| 081 | Biblioteca standard ca cubes separate | ✅ | nucleul rămâne mic |
| 082 | `Shared` doar valori fără referințe la heap | ✅ | heap-uri separate per fir |
| 083 | Canalele copiază containerele în heap-ul destinatarului | ✅ | fără pointeri între heap-uri |
| 084 | Faze de implementare v0.1–v0.5 | ✅ | ordine clară, fără scope nelimitat |
| 085 | Intervale `..` / `..=`, fără `step` | ✅ | suficient pentru bucle |
| 086 | `yield()` rămâne funcție builtin | ✅ | nu are nevoie de obiect |
| 087 | Anularea se face la următorul punct de suspendare | ✅ | cooperativ prin design |
| 088 | Granturile trăiesc cât VM-ul; revocare explicită | ✅ | simplu și previzibil |
| 089 | `[stack]` în `cube.toml` pentru workspace | ✅ | mai puține fișiere |
| 090 | Câmpurile au vizibilitatea clasei; fără `pub` per câmp | ✅ | mai puțină configurare în v0.1 |
| 091 | Redenumire **Neura → Blowfish**; **Neuron → Gills**; prefix C `blow_` / `Blowfish*` | ✅ | decizie de produs; documentele păstrează urma redenumirii |

---

## 13. Întrebări deschise

Doar cele care nu blochează implementarea. Cele rezolvate au intrat în jurnalul
de decizii.

### 13.1 Înainte de primul release

1. **Semnarea bytecode-ului:** algoritm și format de cheie.
2. **Numele registrului:** `Lattice` sau altceva.
3. **Namespace pentru cubes:** plat sau cu scope.
4. **Capabilitatea `threads`:** separată în `cube.toml` sau implicită pe `host`.

### 13.2 La implementare

5. **`BlowfishValue`:** tag de 16 bytes în v0.1; NaN-boxing doar pe host.
6. **Regiuni Gills:** maxim 8 pe MCU.
7. **Task-uri pe MCU:** 4 implicite.
8. **Fire pe host:** 64 implicite; stack fix sau configurabil.
9. **Lock-uri:** nerecursive (recomandat) sau recursive.
10. **`atom` pe 32 de biți:** suport și pentru valori de 64 de biți?
11. **`channel`:** `any` în v0.1; `channel of T` când apar genericele.
12. **`map` pe MCU:** capacitate fixă implicită.
13. **Buget GC:** `gc_budget_us` implicit pe host.

### 13.3 Amânate

14. Features în stil Cargo.
15. Etichete de buclă.
16. `select`, marcat nedeterminist.
17. `wait until ... timeout`.
18. `cube doc`.

---

## 14. Cubes

✅ **DECIS** — sistemul de pachete se numește **cubes**; unealta de build se
numește `cube`.

### 14.1 Vocabular

| Termen | Cargo | Blowfish |
|---|---|---|
| pachet | crate | **cube** |
| manifest | `Cargo.toml` | **`cube.toml`** |
| lockfile | `Cargo.lock` | **`cubes.lock`** |
| registru | crates.io | **Lattice** |
| workspace | workspace | **stack** |
| unitate de build | target | **profile** (`mcu`, `host`) |
| unealtă | `cargo` | **`cube`** |

### 14.2 Structura unui cube

```
gpio/
├── cube.toml
├── src/
│   ├── lib.x        # API-ul public al cube-ului
│   └── main.x       # executabil, opțional
├── tests/
└── examples/
```

### 14.3 Manifest

```toml
[cube]
name        = "gpio"
version     = "0.3.1"
edition     = "2026"
description = "GPIO access for Cortex-M via host grants"
profiles    = ["mcu", "host"]

[capabilities]
requires = ["gpio.read", "gpio.write"]

[limits]
flash_max = "4KiB"
ram_max   = "512B"

[native]
enabled = true

[dependencies]
hal = "1.2"

[targets.cortex-m0]
no_float = true
```

### 14.4 Ce facem diferit față de Cargo

| Diferență | Motiv |
|---|---|
| profilul e centrul, nu un flag | MCU este cazul normal; rezolvatorul refuză un cube incompatibil **înainte** de compilare |
| `cube size` nativ | raport de bytecode și RAM per cube, pentru flash bugetat |
| `cube audit` | capabilitățile întregului arbore, cu diff la upgrade |
| fără build scripts | cod arbitrar la build este cea mai mare gaură de supply chain |
| build reproductibil + bytecode semnat | `cubes.lock` fixează și hash-ul bytecode-ului |
| `cube vendor` | build offline, obligatoriu pentru embedded |

### 14.5 CLI

| Comandă | Ce face |
|---|---|
| `cube new <name>` | cube nou |
| `cube add <cube>` | adaugă dependență |
| `cube build` | compilează la bytecode (rulează Convolutions) |
| `cube size` | raport flash/RAM per cube |
| `cube audit` | capabilități cerute de arbore |
| `cube test` | rulează `tests/` |
| `cube bench` | rulează suita din `BENCHMARKS.md` |
| `cube fmt` | formatare canonică |
| `cube vendor` | copie offline a dependențelor, cu checksum |
| `cube publish` | publică în Lattice |
| `blow run` | execută un `.neb` pe VM (host sau device) |

### 14.6 Reguli

- Un cube declară profilele suportate. Rezolvatorul respinge un arbore care
  conține un cube incompatibil cu profilul cerut, înainte de compilare.
- `no_float` și limitele de flash/RAM se propagă în jos în arbore.
- Fără cod executabil la build. Pașii de build sunt declarați în manifest.
- `cubes.lock` fixează versiune, checksum și hash-ul bytecode-ului rezultat.
  Două build-uri din același lock produc bytecode identic.
- Bytecode-ul poate fi semnat; device-ul verifică semnătura la încărcare.
- Un upgrade care adaugă o capabilitate nouă este afișat explicit de
  `cube audit`. Nu există upgrade silențios de privilegii.

### 14.7 Amânat

- Features combinatorii în stil Cargo. v0.1 are doar `profiles`.
- Registru privat / self-hosted.
- `cube doc`.

### 14.8 Biblioteca standard

Biblioteca standard nu face parte din limbaj. Este un set de cubes oficiale,
fiecare cu capabilitățile lui, auditat ca orice alt cube.

| Cube | Ce oferă | Capabilități cerute |
|---|---|---|
| `core` | string-uri, math, JSON, timp de bază | — |
| `net` | TCP, UDP, adrese | `net.listen`, `net.connect` |
| `http` | server și client HTTP/1.1 | `net.listen`, `net.connect` |
| `ws` | WebSocket | `net.listen`, `net.connect` |
| `fs` | fișiere și directoare | `fs.read`, `fs.write` |
| `gfx` | fereastră, suprafețe, input | `gfx.window` |
| `audio` | redare și captură | `audio.out`, `audio.in` |
| `crypto` | hash, HMAC, RNG | `crypto.rng` |
| `hal` | GPIO, UART, I2C, SPI, ADC | `gpio.*`, `uart.*`, `i2c.*`, `spi.*` |

Reguli:

- Fiecare cube oficial este versionat separat și poate fi exclus din build.
- Un script care nu importă `net` nu are nicio capabilitate de rețea.
- `cube audit` arată exact capabilitățile cerute de arbore.
- Cube-urile oficiale nu conțin `native` decât unde este imposibil altfel, iar
  acelea sunt marcate distinct în audit.

### 14.9 Ce înseamnă „fără limite”

Limbajul nu are limite artificiale: poți scrie servere, clienți, jocuri și
utilitare. Ce nu face este să bage rețeaua, grafica și sistemul de fișiere în
nucleu.

- **Nucleul**: tipuri, control, funcții, clase, enum-uri, interfețe, colecții,
  task-uri, fire, pointeri, `native`.
- **Ecosistemul**: tot restul, ca cubes cu capabilități.

Consecința practică: același limbaj rulează pe un Cortex-M0 și pe un server,
fără dialecte separate. Diferența este ce cubes ai în `cube.toml`, nu ce
sintaxă folosești.

## 15. Native

✅ **DECIS** — limbajul permite cod C nativ, izolat explicit.

### 15.1 Motivație

- Refolosirea driverelor de vendor, care există deja în C.
- Cod critic de performanță: CRC, criptografie, filtre DSP.
- ISR-uri și startup rămân în C, unde le este locul.
- Un proiect existent poate adopta Blowfish fără să rescrie ce funcționează.

### 15.2 Sintaxa

```blow
native c {
    #include <stdint.h>
    #include <stddef.h>

    uint32_t crc32(const uint8_t *p, size_t n) {
        uint32_t crc = 0xFFFFFFFFu;
        for (size_t i = 0; i < n; ++i) {
            crc ^= p[i];
            for (int k = 0; k < 8; ++k) {
                crc = (crc >> 1) ^ (0xEDB88320u & (0u - (crc & 1u)));
            }
        }
        return ~crc;
    }
}

extern func crc32(data: slice u8): u32

func main() {
    val frame = uart.scratch()
    print("crc:", crc32(frame))
}
```

Gramatica:

```ebnf
nativeDecl ::= "native" "c" block_c
```

`block_c` este **text C capturat verbatim**, nu tokenizat de lexerul Blowfish.

Regula de lexare: după `native c {`, lexerul intră în mod brut și numără
acoladele, ignorând cele din interiorul `"..."`, `'...'`, `//` și `/* */`.
Revine în modul Blowfish după acolada de închidere corespunzătoare. Blocurile
`native` nu se imbrichează.

Fiind C real, preprocesorul funcționează în interiorul blocului. Asta nu
contaminează limbajul: `#if defined(BLOW_TARGET_CORTEX_M0)` este o decizie
locală a codului nativ.

### 15.3 `extern func`

Declară un simbol C cu tipuri Blowfish. Nu are corp; simbolul se rezolvă la
link-editare, fie din `native c`, fie din funcțiile înregistrate de host.

```ebnf
externDecl ::= "extern" "func" IDENT "(" [ params ] ")" [ ":" type ]
```

- Tipurile sunt verificate la build contra semnăturii generate.
- Simbol nerezolvat → `E0902`.
- Semnătură incompatibilă → `E0903`.

### 15.4 Maparea de tipuri

| Blowfish | C |
|---|---|
| `u8` … `u64` | `uint8_t` … `uint64_t` |
| `i8` … `i64` | `int8_t` … `int64_t` |
| `f32`, `f64` | `float`, `double` |
| `bool` | `bool` |
| `string` | `const char *`, `size_t` |
| `slice T` | `const T *`, `size_t` |
| `ptr T` | `T *` |
| `@repr(C) class` | pointer la struct-ul echivalent |
| `void` | `void` |

Un `slice T` se transmite ca două argumente: pointer și lungime. Un
`@repr(C) class` se transmite ca pointer la layout-ul C.

### 15.5 Durata de viață a pointerilor

- C-ul **nu are voie** să păstreze pointeri către valori din arenă după
  întoarcere. Arena se resetează, iar pointerul devine stale.
- Pointerii către regiuni acordate de host sunt stabili pe durata grantului și
  pot fi păstrați cât timp grantul e viu.
- `slice` și `string` primesc pointer + lungime; C-ul nu are voie să scrie în
  ele decât dacă tipul declară intenția (parametru `mut`).

### 15.6 Erori

Excepțiile nu traversează granița C. Funcțiile native întorc valori sau status;
VM-ul traduce statusul în excepție doar dacă scriptul cere explicit.

### 15.7 Capabilități și audit

- Un cube cu `native` trebuie să declare `[native] enabled = true` în
  `cube.toml`. Fără asta → `E0901`.
- `cube audit` marchează cube-urile native vizibil, separat de capabilitățile
  de hardware.
- Registry-ul respinge cubes native nesemnate.

### 15.8 Determinism

Build-ul `--deterministic` respinge `native`. Codul C poate face orice, deci nu
poate fi determinist prin construcție.

### 15.9 ISR-uri

Un bloc `native c` poate defini handlere de întrerupere. Ele **nu pot apela
înapoi în VM**: VM-ul nu este reentrant și nu e sigur să ruleze dintr-un
context de întrerupere.

### 15.10 Build

`cube build`:

1. extrage fiecare bloc `native c` într-un fișier `.c` generat;
2. compilează cu toolchain-ul țintei, folosind flag-urile din profil;
3. linkează la binarul host-ului sau la imaginea pentru device;
4. înregistrează compilatorul, versiunea și flag-urile în `cubes.lock`, pentru
   build reproductibil.

### 15.11 Ce se pierde

| Garanție | Cu `native` |
|---|---|
| fără comportament nedefinit | ❌ codul C poate face orice |
| determinism | ❌ |
| sandbox | ❌ rulează cu privilegiile host-ului |
| portabilitate între ținte | ❌ se recompilează per țintă |
| audit de capabilități | ✅, dar trebuie declarat și semnat |

De aceea `native` este escape hatch, la fel ca `raw`: explicit, căutabil cu
`grep -n native` și imposibil de folosit accidental.

## 16. Glosar

- **Arenă** — zonă de memorie din care se alocă liniar, fără eliberare
  individuală; se resetează în bloc.
- **Binding** — numele legat de o valoare într-un scope.
- **Chunk** — unitate de sursă încărcată în VM (fișier, string, buffer).
- **Gazdă / host** — aplicația C care încorporează VM-ul.
- **Profil** — set de capabilități și constrângeri de build (MCU / HOST).
- **Span** — poziția în sursă: linie, coloană, offset, lungime.
- **Tagged union** — valoare care are un discriminant și un payload variabil,
  cu layout cunoscut static.
- **Bytecode** — reprezentarea executabilă produsă de `cube build`, stocată
  în `.neb`; imutabilă la runtime.
- **Chunk** — o funcție compilată: cod, constant pool, dimensiune de frame.
- **Convolutions** — pipeline-ul de optimizare; fiecare pass este un
  **filter**.
- **Cube** — unitate de distribuire a codului Blowfish (pachet).
- **Filter** — un pass individual din Convolutions.
- **Grant** — regiune de memorie acordată scriptului de către host, cu
  permisiuni, endianness și generație.
- **Lattice** — registrul de cubes.
- **Membrane** — granița de încredere dintre host și script.
- **Gills** — subsistemul de memorie: arenă, granturi, pointeri, revocare.
- **Pulse** — unitatea de buget de execuție (pași, timp, memorie).
- **Runner** — build-ul VM fără lexer și parser; rulează `.neb` pe device.
- **Stack** — ansamblu de cubes compilate împreună (workspace).
- **Task** — unitate de execuție cooperativă, pornită cu `spawn`.
- **await** — suspendarea task-ului curent până la terminarea altui task.
- **Scheduler** — coada FIFO deterministă care decide ce task rulează.
- **channel** — coadă FIFO cu capacitate fixă, folosită identic între task-uri
  și între fire; `send` pe plin și `recv` pe gol suspendă.
- **raw** — blocul în care este permis accesul la memorie brută; verificările
  rămân active.
- **slice** — vedere zero-copy `(pointer, lungime)` peste memoria acordată;
  bounds check-ul folosește lungimea, nu regiunea.
- **sink** — callback de output injectat de host; fără el, `print` produce
  `E0502`.
- **modul** — un fișier `.x`; calea `net::tcp` corespunde `src/net/tcp.x`.
- **glob import** — `use modul::*`; aduce doar nume `pub`, iar conflictele între
  două glob-uri sunt eroare la build.
- **thread** — fir de execuție real, pornit cu `thread`; paralel, nedeterminist.
- **join** — așteptarea terminării unui fir și preluarea rezultatului sau a
  excepției.
- **move** — transferul unei valori între fire; expeditorul nu o mai poate folosi.
- **Shared** — celulă de stare partajată; accesul se face exclusiv prin `lock`.
- **atom** — valoare atomică cu ordering explicit (`relaxed`, `acquire`,
  `release`, `acqrel`, `seqcst`).
- **repeat / until** — buclă cu test la sfârșit; corpul rulează cel puțin o
  dată, apoi se repetă cât timp condiția este falsă.
- **wait until** — suspensie cooperativă a task-ului până când o expresie
  devine adevărată; nu este buclă și nu consumă CPU.
- **native** — bloc de cod C compilat la build și legat în host; escape hatch
  pentru UB și execuție arbitrară.
- **extern** — declarație Blowfish a unui simbol C, fără corp, rezolvată la
  link-editare.

---

## 17. Faze de implementare

| Fază | Conținut | Rezultat |
|---|---|---|
| **v0.1** | lexer, parser, verificare, lowering, bytecode, VM, arenă, erori | limbajul rulează |
| **v0.2** | `spawn`, canale, `thread`, `Shared`, `atom`, interfețe | concurență și polimorfism |
| **v0.3** | GC pe host, reactor I/O, `net`, `http`, `ws` | servere |
| **v0.4** | `gfx`, `audio`, `time`, input | jocuri 2D |
| **v0.5** | `native c` complet, `--deterministic`, profiling, `cube fmt` | adopție în proiecte reale |

Reguli de fază:

- O fază nu începe înainte ca precedenta să aibă teste de conformanță verzi.
- Sintaxa se rezervă din v0.1, chiar dacă execuția vine mai târziu. Un program
  care folosește o funcție de fază viitoare dă o eroare clară de build, nu una
  de sintaxă.
- Profilul MCU rămâne referința: orice funcție nouă trebuie să aibă un răspuns
  pentru single-core, fie implementare, fie `E0803` explicit.

Gap-urile față de Rust, Zig și Go, cu prioritatea lor, sunt în
[`COMPARISON.md`](./COMPARISON.md). Primele cinci (generice, `defer`, pattern
guards, iteratori lazy, arbore de anulare) intră în v0.2–v0.3.
