# Blowfish 🐡

**Un limbaj de scripting embedded care încape într-un MCU și nu se comportă ca un limbaj de scripting.**

`C11` · compilat pe host · VM mic pe device · determinist · fără dependențe

---

> Blowfish nu este cipher-ul Blowfish. Blowfish este peștele care arată inofensiv
> până când îl pui într-un build de producție.

## Ce este, în 30 de secunde

Blowfish este un limbaj de scripting pentru aplicații gazdă și microcontrolere.
Sursa se compilează pe host în bytecode `.neb`; pe device rulează doar un VM
mic, fără lexer, fără parser și fără surprize.

Sintaxa combină ce e bun din patru lumi:

| De la | Am luat |
|---|---|
| **C** | modelul de execuție, tipuri fixe, controlul layout-ului |
| **Rust** | imutabilitate implicită, conversii explicite, `match` exhaustiv |
| **Go** | suprafețe curate, formatare canonică, concurrency cooperativă |
| **PHP** | script embedded, map-uri cu ordinea inserării, vibe-ul de „lipește-l în server” |

Rezultatul: un limbaj care arată ca un adult, se compilează ca un compilator
și rulează ca un firmware.

## Ce merge chiar acum

Asta nu e un mockup. E un MVP funcțional, cu **71 de verificări** automate.

| Zonă | Stare |
|---|---|
| lexer, parser, AST în arenă | ✅ |
| verificare nume, aritate, tipuri, duplicate | ✅ |
| clase, câmpuri, metode, `self` | ✅ |
| enum-uri cu payload + `match` exhaustiv | ✅ |
| interfețe + dispatch | ✅ |
| liste, map-uri, metode pe colecții | ✅ |
| GC mark-and-sweep pe host | ✅ |
| Convolutions: folding, propagare, DCE, jump threading | ✅ |
| inlining funcții + metode | ✅ |
| `.neb` determinist + checksum | ✅ |
| runner separat, fără lexer/parser | ✅ |
| ASan + UBSan + LeakSanitizer | ✅ curat |

Ce încă visează: fire reale, `spawn`/`await`, pointeri cu granturi, `raw`,
`native c`, Gills și un profil MCU real. Sunt pe roadmap, nu pe furiș în
README ca și cum ar exista.

## Gust de limbaj

```blow
class Counter {
    value: i64

    func bump() {
        self.value = self.value + 1
    }

    func get(): i64 = self.value
}

var c = Counter(value: 0)
c.bump()
c.bump()
print(c.get())          // 2
```

Fără punct și virgulă. Fără `impl`. Fără moștenire. Fără „am uitat să pun
`mut`”. Compilatorul e prietenos, dar nu naiv.

```blow
enum Event {
    Tick(u32)
    PinChange(u8, bool)
    Fault(u16)
}

func handle(e: Event) {
    match e {
        Tick(ms)        { print("tick", ms) }
        PinChange(p, h) { print("pin", p, h) }
        Fault(code)     { print("fault", code) }
    }
}
```

`match` e exhaustiv. Dacă uiți o variantă, nu ajungi în producție — ajungi în
`E0206`, care e mult mai ieftin.

```blow
interface Shape {
    func area(): i64
}

class Rect from Shape {
    w: i64
    h: i64

    func area(): i64 = self.w * self.h
}

val s: Shape = Rect(w: 2, h: 3)
print(s.area())         // 6
```

Interfețe nominale, verificare structurală, dispatch la runtime. Fără vtable
ascuns, fără magie.

## Quick start

Ai nevoie de un compilator C11 și de `make`. Atât.

```sh
make                    # blow + blow-runner
make test               # 71 verificări
make test-asan          # aceleași teste, cu sanitizers

./blow run examples/hello.x
./blow build examples/hello.x /tmp/hello.neb
./blow-runner run /tmp/hello.neb
```

Cele două binoare sunt intenționat diferite:

| Binar | Ce conține | Pentru ce |
|---|---|---|
| `blow` | lexer, parser, verificator, lowering, optimizer, VM | development pe host |
| `blow-runner` | doar VM + loader `.neb` | device |

Runner-ul refuză sursa `.x`. Dacă vrei să compilezi pe device, folosește un
MCU mai mare sau un limbaj mai mic.

## Cum curge un program

```
 sursă .x
    │
    ▼
 lexer ──► parser ──► verificator ──► lowering ──► Convolutions
                                                       │
                                                       ▼
                                                  Program / .neb
                                                       │
                                                       ▼
                                             VM ──► rezultat
```

- **Verificatorul** prinde nume lipsă, arități greșite, tipuri incompatibile,
  interfețe neimplementate, `match` incomplet, mutații pe `val`.
- **Lowering-ul** produce bytecode pe stivă, un chunk per funcție/metodă.
- **Convolutions** pliază constante, propagă valori, elimină cod mort și
  redirecționează salturile.
- **VM-ul** are frame-uri fixe, colecții, clase, enum-uri și un GC simplu.

## Principii de design

1. **Determinist prin implicit.** Fără ordine de evaluare „depinde de compilator”.
2. **Compilat pe host, executat pe device.** Suprafața de atac a parserului nu
   ajunge pe MCU.
3. **Fără alocări ascunse.** Tot heap-ul trece prin aceeași poartă.
4. **Erori cu cod stabil.** `E0207` nu se schimbă doar pentru că ne-am plictisit.
5. **Niciun fișier sursă peste 200 de linii.** Nu e o regulă de stil; e o
   strategie de supraviețuire la review.
6. **Măsurăm înainte să optimizăm.** Și după. Și încă o dată, cu sanitizers.

## De ce „Blowfish”?

Pentru că e mic, arată amuzant și are colți. Exact ca un limbaj care trebuie
să ruleze într-un microcontroller fără să aducă un runtime de 40 MB după el.

Numele e luat de la pește, nu de la cifrul Blowfish. Cifrul a fost inventat în
1993; limbajul nostru e din 2026 și încă nu are nevoie de un KDF.

## Structura repo-ului

```
src/lexer/     tokeni, scanner
src/ast/       arenă de noduri + dump
src/parser/    recursive descent
src/verify/    tipuri, interfețe, mutabilitate, retururi
src/value/     valorile runtime
src/bytecode/  opcode-uri, chunks, `.neb`
src/lower/     AST -> bytecode + inlining
src/opt/       Convolutions
src/vm/        execuție, GC, colecții, clase, enum-uri
src/cli/       lex, parse, check, run, build
tests/         lexer, parser, verify, lang, opt, inline, neb
```

## Stare

- **v0 / MVP**: funcțional, testat, dar încă înainte de primul profil MCU.
- Clasele au acum semantică de referință; semantică de val e pe listă.
- Fără fire, pointeri, `raw`, `native c`, Gills.
- `.neb` v1 folosește FNV-1a; semnătura criptografică vine cu profilul embedded.

Detalii oneste, fără marketing: [`REVIEW.md`](./REVIEW.md) și
[`STATUS.md`](./STATUS.md).

## Documentație

- [`SPEC.md`](./SPEC.md) — specificația completă, sursa de adevăr
- [`REVIEW.md`](./REVIEW.md) — ghid de review: arhitectură, invariante, abateri
- [`STATUS.md`](./STATUS.md) — ce e livrat și ce urmează
- [`BENCHMARKS.md`](./BENCHMARKS.md) — ce măsurăm
- [`COMPARISON.md`](./COMPARISON.md) — față de Rust, Zig, Go
- [`PRACTICES.md`](./PRACTICES.md) — practici de implementare

## Roadmap

1. Gills: heap-uri separate, granturi, pointeri cu generație.
2. Task-uri cooperative + fire reale: `spawn`, `await`, `thread`.
3. Model de obiecte cu semantică de val pentru clase.
4. `native c` + `extern func` + runner fără libc.
5. Cubes: manifest, dependențe, capabilități, `cube build/audit/size`.
6. Embedding API real, limite de execuție, erori JSON.

## Licență

TBD. Probabil ceva permisiv. Peștele e de acord.

---

**Blowfish v0** — suficient de mic pentru un MCU, suficient de încăpățânat
pentru un review serios.
