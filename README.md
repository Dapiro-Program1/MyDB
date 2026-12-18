# MyDB — Motor de base de datos SQL ligero en C++

MyDB es un motor de base de datos ligero y modular escrito en C++17. Interpreta un subconjunto reducido de SQL desde una línea de comandos, guarda los datos en disco, acelera las búsquedas por clave con un índice hash y se recupera de caídas mediante un registro de escritura previa (WAL).

Es un proyecto de aprendizaje y portafolio: prioriza una arquitectura clara, pruebas automáticas y mediciones reales sobre la compatibilidad con SQL de producción.

## Qué soporta

| Capacidad | Estado |
|---|---|
| `CREATE TABLE`, `INSERT`, `SELECT *`, `DELETE FROM`, `DROP TABLE` | Implementado |
| `SELECT ... WHERE columna = valor` (índice hash en la primera columna, Full Scan en las demás) | Implementado |
| `UPDATE` | **No implementado** |
| Persistencia en disco | Archivos de texto por tabla (`<tabla>.db`) + índice (`<tabla>.idx`) |
| Durabilidad y recuperación | WAL con marcas `BEGIN`/`COMMIT` y reaplicación sin volver a registrar |
| Concurrencia | Bloqueos por tabla (lectores compartidos, escritor exclusivo) dentro de un proceso |
| Pruebas | 66 casos con Catch2 y CI en GitHub Actions |

Las limitaciones completas están en [`docs/usage.md`](docs/usage.md#8-limitaciones-conocidas).

## Arquitectura

```text
Usuario (SQL)
     │
     ▼
  Parser ──► AST ──► Executor ──┬──► WAL ──► storage/wal.log
                                │
                                └──► Table ──┬──► <tabla>.db
                                             └──► HashIndex ──► <tabla>.idx
```

| Módulo | Carpeta | Responsabilidad |
|---|---|---|
| Parser | `src/parser/` | Convierte el SQL en un `ASTNode` |
| Executor | `src/query/` | Ejecuta el AST, coordina WAL, locks y tablas |
| Storage | `src/storage/` | `Table`, `WAL` y `FileManager` (páginas binarias de 4 KB, aún sin integrar con `Table`) |
| Index | `src/index/` | `HashIndex`: mapa clave → offset |
| CLI | `src/CLI/`, `include/CLI.h` | Clase de interacción probada; `main.cpp` usa su propio bucle de lectura |

## Inicio rápido

Requiere `g++` con soporte C++17 (en Windows, MSYS2 UCRT64). Desde la raíz del proyecto:

```powershell
$src = Get-ChildItem src -Recurse -Filter *.cpp | Where-Object Name -ne 'main.cpp' | ForEach-Object FullName
g++ -std=c++17 -I src -I include src\main.cpp $src -o motor_sql.exe
.\motor_sql.exe
```

```text
MyDB > CREATE TABLE users (id, name);
Tabla users creada
MyDB > INSERT INTO users VALUES (1, Daniel);
Registro insertado
MyDB > SELECT * FROM users WHERE id = 1;
1 Daniel
MyDB > exit
```

La guía completa de comandos y una sesión de demostración están en [`docs/usage.md`](docs/usage.md).

## Pruebas

Las pruebas usan Catch2 (`tests/catch.hpp`, un solo archivo) y se ejecutan con un único runner:

```powershell
$src = Get-ChildItem src -Recurse -Filter *.cpp | Where-Object Name -ne 'main.cpp' | ForEach-Object FullName
g++ -std=c++17 -I tests -c tests\test_main.cpp -o build\test_main.o
g++ -std=c++17 -I src -I include -I tests build\test_main.o tests\test_cli.cpp tests\test_wal.cpp tests\test_wal_unit.cpp tests\test_table.cpp tests\test_index.cpp tests\test_executor.cpp tests\test_where.cpp tests\test_storage.cpp tests\test_parser.cpp $src -o build\run_tests.exe
.\build\run_tests.exe
```

El mismo proceso se ejecuta en cada `push` mediante `.github/workflows/build.yml`.

Además, `tests/test_concurrency.cpp` es la prueba de concurrencia del Sprint 9 (bloqueos por tabla). Tiene su propio `main()` y se compila y ejecuta aparte del runner de Catch, por lo que no entra en los 66 casos.

## Rendimiento

Mediciones reales (Intel Core i5-1135G7, 32 GB, SSD, g++ 15.2.0 con `-O2`, una corrida por tamaño). El detalle y la metodología están en [`docs/usage.md`](docs/usage.md#6-benchmarks).

| Medida | Resultado |
|---|---|
| Inserción por el Executor (con WAL) | ≈ 22–25 ms por fila, constante entre 1000 y 5000 filas |
| Búsqueda por clave con el índice (objeto `Table` reutilizado) | 65–88 µs frente a 1.5–5.3 ms del Full Scan (speedup de 19x a 82x, creciente con el tamaño) |
| Misma búsqueda en una sentencia SQL real | ≈ 2.4–3.3x: cada consulta recarga el índice completo |

El índice funciona; la mejora pendiente más rentable es conservarlo en memoria entre consultas.

## Documentación

- [`docs/usage.md`](docs/usage.md): comandos, demostración, WAL, pruebas, benchmarks, análisis de complejidad y limitaciones.
- [`docs/spec.md`](docs/spec.md) y [`docs/Tamaño_de_página.md`](docs/Tamaño_de_página.md): diseño del formato de páginas binarias de 4 KB (`FileManager`).

## Entorno de desarrollo (Windows)

1. Instala **MSYS2** desde <https://www.mingw-w64.org/downloads/> y, en la terminal UCRT64, el compilador con `pacman -S mingw-w64-ucrt-x86_64-gcc`.
2. Agrega la carpeta `bin` del compilador al `Path` del sistema (por ejemplo `C:\msys64\ucrt64\bin`): **Inicio** → "Editar las variables de entorno del sistema" → **Variables de entorno…** → `Path` → **Editar** → **Nuevo**.
3. Verifica la instalación en PowerShell:

   ```powershell
   g++ --version
   ```

4. *(Opcional, VS Code)* Para compilar con C++17 desde el editor, ajusta en `tasks.json`:

   ```json
   "args": ["-std=c++17", "-g", "${file}", "-o", "${fileDirname}\\${fileBasenameNoExtension}.exe"]
   ```

## Estado del proyecto

**Sprint 10 — Tests, benchmarks, documentación y limpieza: completado.**

Las mejoras futuras (índice en memoria, inserción más rápida, integración de `FileManager`, `UPDATE`) están listadas en [`docs/usage.md`](docs/usage.md#10-mejoras-futuras).
