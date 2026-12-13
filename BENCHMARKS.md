# Blowfish — Benchmarks și metodă de măsurare

Status: specificat, nimic măsurat încă (nu există implementare).

Scopul documentului: să definească **ce înseamnă „eficient”** pentru Blowfish
înainte să scriem prima optimizare. Fără asta, orice discuție despre
performanță este o opinie.

---

## 1. Principii

1. **Măsori înainte să optimizezi.** Nicio optimizare nu intră în cod fără un
   benchmark care arată câștigul și unul care arată că nu a stricat altceva.
2. **Numără instrucțiuni, nu doar timp.** Contorul de pași al VM-ului este
   determinist și reproductibil pe orice host. Timpul pe perete e zgomotos.
3. **Separat pe profil.** Un rezultat pe desktop nu spune nimic despre un
   Cortex-M0. Se raportează per țintă.
4. **Corectitudinea înainte de viteză.** Fiecare benchmark are un rezultat de
   referință produs de echivalentul lui în C. Dacă output-ul diferă, timpul
   nu contează.
5. **Regresie = eșec.** O modificare care încetinește orice workload cu peste
   5% se respinge sau se justifică explicit.

---

## 2. Metrici

| Metrică | Unitate | De ce contează |
|---|---|---|
| `bytecode_bytes` | bytes | flash-ul ocupat pe device |
| `instructions` | pași VM | costul real de execuție, determinist |
| `arena_peak` | bytes | RAM-ul maxim folosit de script |
| `frame_peak` | bytes | stiva VM; pe MCU e critică |
| `heap_peak` | bytes | vârful heap-ului GC pe host |
| `gc_pause_max` | µs | cea mai lungă pauză a colectorului |
| `wall_time` | µs | latența reală pe țintă |
| `worst_case_latency` | µs | bucla de control are nevoie de un maxim, nu de o medie |
| `host_memory` | bytes | memoria VM-ului însuși (structuri, tabele) |
| `build_time` | ms | cât durează `cube build` pe host |

`instructions` trebuie să fie **identic** pe orice host pentru același input și
același bytecode. Dacă nu e, avem o sursă de nedeterminism și e un bug.

---

## 3. Workload-uri

Opt programe mici, fiecare izolat pe o singură axă. Toate au echivalent C scris
manual, compilat `-O2`, ca referință.

| # | Nume | Ce face | Ce testează | Metrică principală |
|---|---|---|---|---|
| 1 | `control_loop` | 10 000 iterații cu aritmetică `i32` și ramificații | dispatch, buclă, salturi | `instructions`, `wall_time` |
| 2 | `ring_buffer` | push/pop pe un buffer circular de 256 bytes | indexare verificată, acces la `list` | `instructions`, `arena_peak` |
| 3 | `frame_parse` | parcurge un buffer de bytes cu `ptr u8`, calculează checksum | pointeri, `raw`, bounds check | `instructions`, `worst_case_latency` |
| 4 | `fir_filter` | filtru FIR pe `list` de `f32` | aritmetică float, bucle imbricate | `wall_time` (pe ținte cu FPU) |
| 5 | `enum_dispatch` | 100 000 de `match` pe un tagged enum cu 4 variante | salturi, densitate de cod | `instructions`, `bytecode_bytes` |
| 6 | `map_build` | 100 inserări + 1 000 căutări într-un `map` | tabelă hash, alocare | `instructions`, `arena_peak` |
| 7 | `string_build` | concatenare a 1 000 de fragmente | alocare, copiere, presiune pe arenă | `arena_peak`, `wall_time` |
| 8 | `mmio_sim` | 10 000 citiri/scrieri volatile pe un bloc de registre simulat | costul verificărilor pe pointeri, bariere | `instructions` |
| 9 | `threads_scaling` | același calcul rulat pe 1, 2 și 4 fire | overhead de fir, scalare | `wall_time`, `speedup` |
| 10 | `gc_churn` | alocă și aruncă 1 000 000 de obiecte mici | throughput GC, pauze | `heap_peak`, `gc_pause_max` |

Workload-ul 8 este cel mai important pentru poziționarea limbajului: dacă
accesul la hardware e lent, tot argumentul „embedded” cade.

### 3.1 Ce **nu** măsurăm încă

- Programe mari (peste 2 000 de linii) — nu avem încă un compilator care să le
  deservescă.
- Concurență — nu există în v0.1.
- Încărcare de module — nu există în v0.1.

Se adaugă când există funcționalitatea, nu înainte.

### 3.2 Cum se măsoară paralelismul

Workload-urile care folosesc `thread` nu se măsoară prin `instructions`:
interleaving-ul este nedeterminist, deci numărul de instrucțiuni nu mai are o
valoare unică.

Pentru ele se raportează:

- `wall_time` și `speedup` față de varianta secvențială;
- echivalența output-ului cu rularea secvențială, verificată byte cu byte;
- numărul de fire și topologia mașinii.

Build-ul `--deterministic` nu acceptă aceste workload-uri, iar un workload care
folosește `thread` nu poate impune prag de regresie pe `instructions`.

---

## 4. Ținte de măsurare

| Țintă | De ce | Constrângeri relevante |
|---|---|---|
| Cortex-M0+ | profilul de referință | fără FPU, 32 KB flash, 8 KB RAM, fără cache |
| Cortex-M4F | embedded cu FPU | FPU hardware, 256 KB flash, 64 KB RAM |
| ARM64 Linux | embedded Linux / host | FPU, cache, OS |

Pe Cortex-M se măsoară cicluri cu `DWT->CYCCNT`. Pe Linux, `clock_gettime`
monotonic. Fără `printf` în bucla măsurată.

---

## 5. Protocol de măsurare

1. Compilare cu flag-uri fixe, consemnate în rezultat.
2. Cinci rulări per workload; se raportează **mediana** și **maximul**.
3. Fiecare rulare pornește cu arenă resetată și VM proaspăt.
4. Se consemnează: commit, țintă, flag-uri, versiune bytecode.
5. Rezultatele intră în `bench/results/<data>-<target>.csv`, nu se editează
   manual în document.

Format CSV:

```
workload,bytecode_bytes,instructions,arena_peak,frame_peak,wall_us,worst_us
control_loop,412,30122,0,128,91,104
```

---

## 6. Praguri de acceptare

Se aplică la fiecare release, nu la fiecare commit:

| Criteriu | Prag | Motiv |
|---|---|---|
| Regresie per workload | ≤ 5% | zgomot de măsurare plus toleranță |
| `bytecode_bytes` agregat | ≤ 2.0× bytes de sursă | un limbaj care își dublează codul nu e pentru flash mic |
| `instructions` determinist | identic pe toate host-urile | altfel avem un bug de semantică |
| `arena_peak` | ≤ limita configurată pentru profilul MCU | altfel nu rulează pe țintă |
| `gc_pause_max` | ≤ 2 ms pe host | serverele nu pot avea pauze lungi |
| Corectitudine vs C | output identic | prioritar față de orice metrică |

Pragul de 2.0× este orientativ pentru v0.1. Se strânge după primele măsurători
reale, nu înainte.

---

## 7. Scara de optimizări și când le activăm

Fiecare nivel se activează **doar** dacă benchmark-urile arată câștig și nu
apare regresie.

| Nivel | Optimizare | Când | Așteptare |
|---|---|---|---|
| L0 | niciuna — referință corectă | v0.1 | baseline |
| L1 | constant folding, dead code, jump threading | v0.1, la build | bytecode mai mic |
| L2 | sloturi statice de variabile, direct threading, superinstrucțiuni | v0.2 | 20–40% mai puține dispatch-uri |
| L3 | opcode-uri specializate pe tip din faptele verificării | v0.3 | 15–40% pe cod dinamic |
| L4 | escape analysis → alocare pe stivă | v0.3+ | mai puțină presiune pe arenă |

Regula: **L2 nu începe înainte ca L0 și L1 să fie verzi pe toate cele opt
workload-uri.**

---

## 8. Anti-tipare

- Optimizarea dispatch-ului înainte de a ști dimensiunea bytecode-ului.
- Măsurarea timpului pe desktop și extrapolarea la MCU.
- „Arată bine în micro-benchmark” fără un workload realist.
- Introducerea de cache-uri care ascund costul real pe un target fără cache.
- Comparații cu Lua/Wren fără același algoritm și aceeași țintă. C este
  referința; restul e informativ.
- Optimizări care depind de comportament nedefinit sau de ordinea de evaluare
  a compilatorului C al host-ului.

---

## 9. Legătura cu specificația

- Formatul bytecode-ului: `SPEC.md` §4.4.
- Modelul de pointeri și costul verificărilor: `SPEC.md` §9.
- Codurile de eroare pentru limite: `E0401`–`E0404`, `SPEC.md` §8.2.
