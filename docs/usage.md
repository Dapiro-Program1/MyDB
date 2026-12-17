# MyDB — Guía de uso

Motor de base de datos SQL ligero y modular en C++17. Esta guía explica cómo compilarlo, qué comandos acepta, cómo se prueba y qué rendimiento tiene, con **mediciones reales** y sus condiciones.

---

## 1. Arquitectura

```text
Usuario (SQL)
     │
     ▼
  Parser ──► AST (ASTNode) ──► Executor ──┬──► WAL ──► storage/wal.log
                                          │
                                          └──► Table ──┬──► <tabla>.db   (datos)
                                                       └──► HashIndex ──► <tabla>.idx
```

| Módulo | Carpeta | Responsabilidad |
|---|---|---|
| Parser | `src/parser/` | Convierte el texto SQL en un `ASTNode` y se lo entrega al Executor |
| Executor | `src/query/` | Interpreta el AST, coordina WAL, locks por tabla y `Table` |
| Table | `src/storage/` | Lee y escribe el archivo de la tabla y mantiene el índice |
| HashIndex | `src/index/` | Mapa `clave → offset` en el `.db`, persistido en `<tabla>.idx` |
| WAL | `src/storage/` | Registro previo de cada operación para recuperarse de fallos |
| FileManager | `src/storage/` | Capa de páginas binarias de 4 KB (ver nota abajo) |
| CLI | `src/CLI/`, `include/CLI.h` | Clase de interacción con el usuario (ver nota abajo) |

> **Notas de alcance**
>
> - **Persistencia actual:** `Table` guarda los datos como **texto** (`<tabla>.db`: primera línea = columnas, una fila por línea, valores separados por coma). `FileManager` implementa páginas binarias de 4 KB y está probado, pero hoy `Table` no lo usa. `docs/spec.md` y `docs/Tamaño_de_página.md` describen ese diseño de páginas.
> - **CLI:** la clase `CLI` existe y tiene pruebas, pero `main.cpp` usa su propio bucle de lectura.

---

## 2. Compilar y ejecutar

Requisitos: `g++` con soporte C++17 (MSYS2 UCRT64) en el `PATH`. No hay CMake: se compila con g++ directamente desde la **raíz del proyecto**.

```powershell
$src = Get-ChildItem src -Recurse -Filter *.cpp | Where-Object Name -ne 'main.cpp' | ForEach-Object FullName
g++ -std=c++17 -I src -I include src\main.cpp $src -o motor_sql.exe
.\motor_sql.exe
```

> El motor crea storage/ si no existe. Los archivos de cada tabla se crean en el directorio actual.
---

## 3. Comandos soportados

| Comando | Ejemplo |
|---|---|
| Crear tabla | `CREATE TABLE users (id, name);` |
| Insertar | `INSERT INTO users VALUES (1, Daniel);` |
| Consultar todo | `SELECT * FROM users;` |
| Consultar con filtro | `SELECT * FROM users WHERE id = 2;` |
| Vaciar tabla | `DELETE FROM users;` |
| Eliminar tabla | `DROP TABLE users;` |
| Salir | `exit` |

Reglas del dialecto:

- El `;` final es opcional y las palabras clave no distinguen mayúsculas.
- Las columnas son solo **nombres** (no hay tipos de datos).
- La **primera columna es la clave indexada**.
- `WHERE` admite **una sola condición con `=`**, y el valor no puede contener espacios.
- Los valores no pueden contener `,` (separador del archivo) ni `|` (separador del WAL).
- Una entrada vacía se ignora y un comando desconocido muestra `Comando no reconocido`.

### Sesión de demo

```text
MyDB > CREATE TABLE users (id, name);
Tabla users creada
MyDB > INSERT INTO users VALUES (1, Daniel);
Registro insertado
MyDB > INSERT INTO users VALUES (2, Maria);
Registro insertado
MyDB > INSERT INTO users VALUES (3, Carlos);
Registro insertado
MyDB > SELECT * FROM users;
id name
1 Daniel
2 Maria
3 Carlos
MyDB > SELECT * FROM users WHERE id = 2;
2 Maria
MyDB > SELECT * FROM users WHERE name = Maria;
2 Maria
MyDB > SELECT * FROM users WHERE id = 99;
Registro no encontrado
MyDB > SELECT * FROM users WHERE age = 20;
Columna no encontrada
MyDB > DELETE FROM users;
MyDB > SELECT * FROM users;
id name
MyDB > DROP TABLE users;
Tabla eliminada
MyDB > exit
```

Cómo se resuelve cada `SELECT ... WHERE`:

- `WHERE id = 2` → la columna es la **clave**: búsqueda por **HashIndex** y un solo `seek` al `.db`.
- `WHERE name = Maria` → columna sin índice: **Full Scan** y devuelve todas las coincidencias.

---

## 4. Durabilidad y recuperación (WAL)

Cada operación de escritura (`CREATE`, `INSERT`, `DELETE`, `DROP`) sigue este orden, bajo un lock exclusivo de la tabla:

```text
WAL.append("INSERT|users|1|Daniel")   →  BEGIN|<id>|INSERT|users|1|Daniel
WAL.flush()
aplicar la operación a la tabla
WAL.commit(<id>)                      →  COMMIT|<id>
```

Al arrancar, `Executor::recoverWAL()` lee el log y **reaplica las operaciones sin `COMMIT`**, llamando a `Table` directamente para no volver a registrarlas (así no hay bucle de recuperación). Después limpia el log.

- **Idempotencia:** un `INSERT` pendiente se omite si la fila ya está en el `.db` (el fallo ocurrió entre aplicar y confirmar), y en ese caso se reconstruye el índice desde el `.db`.
- **Escritura truncada:** una última línea del log sin salto de línea (corte durante la escritura) se descarta.
- **Líneas corruptas:** se ignoran sin abortar la recuperación.
- **Ids:** el `WAL` continúa la numeración del log existente, de modo que un `COMMIT` viejo nunca confirma una operación nueva.

---

## 5. Pruebas

Se usa **Catch2** en su versión single-header (`tests/catch.hpp`). Todos los tests crean sus archivos con nombres únicos, usan un WAL propio y los borran al terminar.

```powershell
$src = Get-ChildItem src -Recurse -Filter *.cpp | Where-Object Name -ne 'main.cpp' | ForEach-Object FullName
g++ -std=c++17 -I tests -c tests\test_main.cpp -o build\test_main.o      # una sola vez
g++ -std=c++17 -I src -I include -I tests build\test_main.o `
    tests\test_cli.cpp tests\test_wal.cpp tests\test_wal_unit.cpp tests\test_table.cpp `
    tests\test_index.cpp tests\test_executor.cpp tests\test_where.cpp `
    tests\test_storage.cpp tests\test_parser.cpp $src -o build\run_tests.exe
.\build\run_tests.exe                  # suite completa (63 casos)
.\build\run_tests.exe "[where]"        # solo un grupo
```

| Archivo | Etiqueta | Casos | Qué cubre |
|---|---|---|---|
| `test_cli.cpp` | `[cli]` | 3 | Estado inicial, resultado mostrado y comando de salida |
| `test_wal.cpp` | `[wal]` | 6 | Crashes simulados a nivel Executor: antes de aplicar, antes del `COMMIT`, orden de reaplicación, registro truncado |
| `test_wal_unit.cpp` | `[walunit]` | 5 | `WAL` aislado: ids, `recover`, `clear`, líneas corruptas, ids de sesiones anteriores |
| `test_table.cpp` | `[table]` | 8 | `create`, `insert`, `selectAll`, `getColumnIndex`, `selectByKey`, persistencia del índice, `remove` |
| `test_index.cpp` | `[hashindex]` | 9 | `HashIndex`: insertar, buscar, `save`/`load`, claves con espacios |
| `test_executor.cpp` | `[executor]` | 6 | SQL completo hasta el `.db`: `CREATE`, `INSERT`, `SELECT`, `DELETE`, `DROP`, `COMMIT` en el WAL |
| `test_where.cpp` | `[where]` | 6 | `WHERE` por clave, por columna sin índice, inexistente, multicoincidencia |
| `test_storage.cpp` | `[storage]` | 9 | `FileManager`: páginas, persistencia, rangos, archivo vacío, cabecera protegida |
| `test_parser.cpp` | `[parser]` | 9 | Mayúsculas, `;` opcional, recorte de espacios, entrada vacía, palabras clave dentro de nombres y operadores de `WHERE` |

Los casos con la etiqueta `[probe]` nacieron como sondas sobre riesgos concretos y detectaron los defectos corregidos durante el Sprint 10 (ver sección 8).

Además, `tests/test_concurrency.cpp` es una prueba de corrección bajo concurrencia (resultado OK), no de rendimiento, y no cubre DELETE ni DROP concurrentes. Los 2496 ms son informativos y no deben citarse como una medida.

---

## 6. Benchmarks

Código: `tests/bench_insert_query.cpp` (ejecutable aparte, **compilado con `-O2`**).

```powershell
$src = Get-ChildItem src -Recurse -Filter *.cpp | Where-Object Name -ne 'main.cpp' | ForEach-Object FullName
g++ -std=c++17 -O2 -I src -I include -I tests tests\bench_insert_query.cpp $src -o build\bench_insert_query.exe
.\build\bench_insert_query.exe              # N = 1000, 2000, 5000
.\build\bench_insert_query.exe 1000         # tamaños personalizados
```

### Condiciones de la medición

| | |
|---|---|
| CPU | 11th Gen Intel Core i5-1135G7 @ 2.40 GHz |
| RAM | 32 GB |
| Disco | SSD |
| Compilador | g++ 15.2.0 (MSYS2 UCRT64), `-std=c++17 -O2` |
| Repeticiones | Full Scan 50 · HashIndex warm 1000 · consultas cold 50 |
| Corridas | **Una por tamaño.** N = 1000 se repitió: la inserción varió un 2 % y las consultas hasta un 11 % |

### Qué significan *warm* y *cold*

- **Warm:** un único objeto `Table` reutilizado. Mide el costo de la estructura (índice contra recorrido).
- **Cold:** un `Table` nuevo por consulta. Es lo que ocurre en una sentencia SQL real, porque el constructor de `Table` carga el `.idx` completo.
- **Speedup** = tiempo del Full Scan / tiempo del HashIndex. Un valor mayor que 1.0x significa que el índice fue más rápido.

### Resultados

| N | Inserción (ms/op) | Full Scan warm (µs) | Hash warm (µs) | Speedup warm | Full Scan cold (µs) | Hash cold (µs) | Speedup cold |
|---|---|---|---|---|---|---|---|
| 1000 | 24.9 | 1651.8 | 86.6 | 19.1x | 3317.0 | 1191.2 | 2.8x |
| 2000 | 21.9 | 2299.2 | 75.2 | 30.6x | 3590.1 | 1092.1 | 3.3x |
| 5000 | 22.4 | 5344.6 | 65.1 | 82.1x | 9595.6 | 3507.6 | 2.7x |

Inserción total: 24.9 s, 43.8 s y 111.8 s respectivamente. La clave buscada es siempre la **última fila** (peor caso del Full Scan).

### `DELETE`, `DROP` y recuperación

Benchmark de `tests/bench_table_ops.cpp`, compilado con `-O2`. Los archivos `.db` y `.idx` se preparan antes de iniciar el cronómetro; el tiempo incluye el método del `Executor`, el WAL y la construcción de `Table`, pero excluye la creación de los datos. `DELETE` y `DROP`: promedio de 10 ejecuciones; recuperación: promedio de 3 ejecuciones, cada una con 3 `INSERT` pendientes.

| Filas N | `DELETE FROM` (ms) | `DROP TABLE` (ms) | Recuperación (ms, P=3) |
|---:|---:|---:|---:|
| 100 | 5.296 | 4.818 | 19.491 |
| 10 000 | 9.823 | 9.847 | 51.138 |
| 100 000 | 60.165 | 48.346 | 398.809 |

Las tres columnas corresponden a una sola corrida completa del benchmark en el equipo descrito arriba; dentro de esa corrida, `DELETE` y `DROP` promedian 10 operaciones cada uno y recuperación promedia 3. Sirven para observar tendencia, no como umbral portable. El costo fijo de E/S/WAL se nota en tablas pequeñas. Para repetir:

```powershell
g++ -std=c++17 -O2 -I src tests\bench_table_ops.cpp src\query\executor.cpp src\parser\ast.cpp src\storage\table.cpp src\index\HashIndex.cpp src\storage\WAL.cpp -o build\bench_table_ops.exe
New-Item -ItemType Directory -Force build\ops-run
Push-Location build\ops-run
..\bench_table_ops.exe
Pop-Location
```

### Descomposición de la inserción (N = 1000)

| Capa | µs/op | Diferencia |
|---|---|---|
| `Table` reutilizado (append al `.db` + guardar `.idx`) | 22 076 | — |
| `Table` nuevo por fila (+ cargar el `.idx`) | 22 528 | +0.45 ms |
| Executor completo (+ WAL + locks) | 24 385 | +1.9 ms |

### Lectura de los resultados

1. **El costo de insertar es prácticamente constante** (~22–25 ms por fila, unas 40 inserciones por segundo) entre N = 1000 y 5000, y ~90 % está dentro de `Table::insert`. El WAL y los locks suman ~2 ms (la diferencia sale de dos corridas separadas: ±1 ms de ruido). **No se aisló el motivo** de que `Table::insert` cueste ~22 ms: son dos ciclos de abrir, escribir y cerrar archivos (`.db` y `.idx`), pero no se midió cuánto aporta el sistema de archivos del sistema operativo.
2. **El HashIndex es O(1) frente a O(N) del Full Scan** en régimen warm: el Full Scan crece de 1.7 a 5.3 ms mientras el HashIndex se mantiene en ~65–88 µs, así que el speedup crece con N (19x → 82x). Esos ~65–88 µs no son la búsqueda en el mapa: son la apertura del archivo, el `seek` y la lectura de la fila.
3. **Por SQL, el índice rinde solo ~2.4–3.3x.** Cada `SELECT` crea un `Table` nuevo y su constructor recarga todo el `.idx`, de modo que la consulta indexada sigue costando O(N). El índice funciona; el cuello de botella es que no se conserva entre consultas. Esto también explica por qué el primer benchmark del proyecto daba ≈1.23x: medía el caso cold.

---

## 7. Análisis de complejidad

*N* = filas de la tabla · *L* = líneas del WAL · *P* = operaciones pendientes al recuperar.

| Operación | Diseño ideal | Implementación actual | Medido |
|---|---|---|---|
| `INSERT` | O(1): append + insertar en el mapa | **O(N)** por operación: se recarga el `.idx` (Executor) y se guarda completo en cada inserción | 22–25 ms/op, constante para N ≤ 5000; dominado por E/S de archivos |
| `SELECT *` | O(N) | O(N) | Recorrer 1000–5000 filas: 1.5–5.3 ms (Full Scan warm) |
| `SELECT ... WHERE <clave> = v` | O(1) promedio | O(1) la búsqueda, **O(N) por consulta** al cargar el `.idx` | warm 65–88 µs · cold 1.1–3.5 ms |
| `SELECT ... WHERE <otra columna> = v` | O(N) | O(N) (Full Scan) | Igual que el Full Scan |
| `DELETE FROM` | O(1) en datos | El truncado de `.db` y el guardado del índice vacío son O(1) respecto a N, pero cada sentencia SQL construye `Table` y carga todas las entradas del `.idx`: **O(N) total por SQL** | 5.296 ms (100) · 9.823 ms (10k) · 60.165 ms (100k) |
| `DROP TABLE` | O(1) | Borrar los dos archivos es O(1) respecto a N, pero cada sentencia SQL construye `Table` y carga primero todas las entradas del `.idx`: **O(N) total por SQL** | 4.818 ms (100) · 9.847 ms (10k) · 48.346 ms (100k) |
| Escritura en el WAL | O(1) | `append` + `flush` por operación | Incluida en los ~1.9 ms de la tabla anterior |
| Recuperación | O(L) si no hay pendientes | Lectura del WAL O(L); cada `INSERT` pendiente carga el índice, escanea filas y reescribe el índice: **O(L + P·N)** para tamaño máximo N | 19.491 ms (N=100, P=3) · 51.138 ms (10k) · 398.809 ms (100k) |

---

## 8. Limitaciones conocidas

- **Sin `UPDATE`** y sin tipos de datos: el esquema es la lista de nombres de columna.
- **Dialecto mínimo:** una condición `=` por `WHERE`; sin `JOIN`, `ORDER BY` ni agregaciones.
- **Separadores:** los valores no pueden contener `,` ni `|`.
- **Transacciones:** el WAL cubre cada operación individual, no grupos de sentencias.
- **Concurrencia:** hay locks por tabla (lectores compartidos, escritor exclusivo) dentro de un único proceso. No hay coordinación entre procesos.
- **Corrección pendiente en `Table::remove()`:** vacía el `.db`, pero deja el índice viejo en memoria y en `.idx`. Si se inserta otra fila después del `DELETE`, una clave vieja puede apuntar al offset de la nueva fila y devolverla incorrectamente. El test actual solo busca la clave inmediatamente después de vaciar, antes de que se reutilicen offsets.
- **Corrección pendiente en `Table::drop()`:** ignora el resultado de `::remove`. Si el sistema operativo no puede borrar un archivo, `dropTable()` aun así imprime éxito y confirma la operación en el WAL; la recuperación tampoco detecta el fallo. La ausencia del archivo sí debe seguir siendo idempotente.
- **Inserción lenta** (~24 ms/op) y consulta indexada limitada a ~3x en uso SQL (sección 6).
- **`FileManager`** (páginas binarias) no está integrado con `Table`.

### Clasificación de la prueba de concurrencia

`tests/test_concurrency.cpp` es una **prueba de corrección bajo concurrencia**, no un benchmark: comprueba las filas, los ids, los offsets del índice y que recuperar el WAL no duplique filas. En esta corrida pasó (`RESULTADO: OK`) y mostró 2496 ms para la fase concurrente, pero esas medidas son informativas y no deben citarse como una medida, por lo que no demuestra rendimiento ni ausencia de regresiones de tiempo. Tampoco cubre `DELETE`/`DROP` concurrentes. Para afirmaciones de rendimiento se usa el benchmark separado; para ampliar cobertura de corrección convendría probar escrituras destructivas en concurrencia y fallos de borrado.

### Defectos encontrados y corregidos en el Sprint 10

Los tests encontraron, y corrigieron, estos defectos:

| Defecto | Corrección |
|---|---|
| `WAL` reutilizaba ids de sesiones anteriores y un `COMMIT` viejo ocultaba operaciones nuevas | El constructor continúa la numeración del log existente |
| `HashIndex::load` perdía las entradas siguientes a una clave con espacios | Se separa clave y offset por el último espacio de cada línea |
| `DROP TABLE` no borraba los archivos reales de la tabla | `dropTable` usa `Table::drop()`, igual que la recuperación |
| `SELECT ... WHERE` se ignoraba por completo en el Executor | Índice para la primera columna y Full Scan para el resto, con mensajes de error |
| El parser confundía `WHERE` y `VALUES` dentro de un nombre de tabla | Búsqueda de la palabra clave como palabra completa |
| Entrada vacía en el parser (comportamiento indefinido) | Se ignora |
| `INSERT` en una tabla inexistente creaba un archivo sin encabezado | Se rechaza con un mensaje |
| `FileManager::open` aceptaba archivos vacíos y `writePage(0)` pisaba la cabecera | `open` valida la cabecera y `writePage` rechaza la página 0 |

---

## 9. Defectos encontrados y corregidos

Las pruebas del Sprint 10 detectaron los siguientes defectos. Varios nacieron como sondas (etiqueta `[probe]`) sobre riesgos identificados al leer el código, y cada corrección quedó cubierta por una prueba.

| Componente | Síntoma | Causa raíz | Corrección | Prueba |
|---|---|---|---|---|
| WAL | Tras reiniciar, una operación pendiente podía descartarse en la recuperación | El constructor reiniciaba los ids en 1 y `recover()` cruza `BEGIN` y `COMMIT` por id: un `COMMIT` de una sesión anterior confirmaba la operación nueva | El constructor continúa la numeración desde el mayor id del log existente | `[walunit]` ids de una sesión anterior no ocultan operaciones nuevas |
| HashIndex | Con una clave con espacios (por ejemplo `Daniel Perez`), `load` perdía esa entrada y todas las siguientes | `load` leía `clave offset` con `>>`: el espacio de la clave dejaba el flujo en error y cortaba la carga | Se separan clave y offset por el último espacio de cada línea y las líneas corruptas se ignoran una a una | `[hashindex]` una clave con espacios sobrevive a save y load |
| Executor | `DROP TABLE` informaba éxito pero dejaba el `.db` y el `.idx` en disco | `dropTable` borraba `storage/<tabla>.tbl`, una ruta que `Table` ya no usa, mientras la recuperación sí usaba `Table::drop()` | `dropTable` usa `Table::drop()`, la misma ruta que la recuperación | `[executor]` DROP TABLE elimina los archivos de la tabla |
| Executor | `SELECT ... WHERE` devolvía todas las filas | `selectAll` nunca consultaba `hasWhere` | Búsqueda por `HashIndex` en la primera columna y Full Scan en las demás, con mensajes para columna o clave inexistentes | `[where]` (6 casos) |
| Parser | Un nombre de tabla que contenía `WHERE` o `VALUES` (por ejemplo `t_where_kw`) rompía la consulta | La palabra clave se buscaba como subcadena y el primer acierto estaba dentro del nombre | Se busca como palabra completa (`findKeyword`) | `[where]` y `[parser]` |
| Parser | Una entrada vacía producía comportamiento indefinido | `execute` evaluaba `query.back()` sobre una cadena vacía | Se ignora la entrada vacía | `[parser]` una entrada vacía no rompe el parser |
| Parser | `WHERE id > 1` se ejecutaba como `id = 1` | `parseSelect` leía el signo sin validarlo | Se rechaza todo operador distinto de `=` con un mensaje | `[parser]` un operador distinto de `=` no se interpreta como igualdad |
| Table | `INSERT` en una tabla inexistente creaba un archivo sin encabezado | `insert` abre en modo *append*, que crea el archivo si falta | Se comprueba la existencia antes de abrir y se rechaza con un mensaje | `[parser]` INSERT en una tabla inexistente no crea el archivo |
| FileManager | `open` aceptaba un archivo vacío y `writePage(0)` sobrescribía la cabecera | `open` no comprobaba la lectura de la cabecera y `writePage` solo validaba el límite superior | `open` valida la cabecera y `writePage` rechaza la página 0 | `[storage]` (2 casos) |
| Table | Tras `DELETE FROM`, una clave borrada podía devolver una fila insertada después | `remove()` truncaba el `.db` pero no vaciaba el índice, en memoria ni en el `.idx`, y la fila nueva reutilizaba el offset | `remove()` vacía el índice y guarda el `.idx` | `[table]` remove limpia el índice (2 casos) |

---

## 10. Mejoras futuras

- **Conservar el índice en memoria entre consultas** (potencial de ~80x en lugar de ~3x por SQL).
- **No guardar el `.idx` en cada inserción**: persistirlo de forma diferida y reconstruirlo desde el `.db` (`Table::rebuildIndex()` ya existe) tras un fallo.
- Hacer que `Parser::parse()` devuelva el AST, para probar el parser aislado de la ejecución.
- Usar `FileManager` como backend de páginas de `Table`.
- Soportar `UPDATE` y tipos de datos.
