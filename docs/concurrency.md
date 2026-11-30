# Concurrencia y modelo de bloqueo

## Modelo de bloqueo

- `executor` mantiene un registro estático de `shared_mutex`, uno por nombre de tabla. El registro es compartido entre instancias de `executor`; los nombres se normalizan a minúsculas para que variantes de mayúsculas compartan el mismo lock en Windows.
- `SELECT` toma un `shared_lock`, por lo que varios lectores pueden consultar una tabla simultáneamente.
- `CREATE`, `INSERT`, `DELETE` y `DROP` toman un `unique_lock`, de modo que las escrituras sobre la misma tabla se ejecutan de forma exclusiva y no se solapan con sus lectores.
- El mutex del registro solo protege la búsqueda o creación del lock de tabla; no se mantiene mientras se realiza I/O. Los locks de tabla usan RAII y se liberan al salir de cada operación.
- `FileManager` protege su estado mutable (flujo, cursor, cabecera y nombre de archivo) con un `mutex` por instancia. `WAL` protege su flujo y contador de operaciones con un `mutex` por instancia.

El alcance es bloqueo a nivel de tabla: operaciones en tablas distintas no esperan por el lock de una tabla entre sí. Las operaciones que comparten los recursos propios de un objeto `FileManager` o `WAL` se serializan mediante el mutex de ese objeto.

## Prueba de concurrencia

`tests/test_concurrency.cpp` ejecuta 4 escritores y 4 lectores en cada una de dos tablas, todos usando una instancia compartida de `executor`. Cada escritor inserta 50 filas. La prueba comprueba:

- cero excepciones en los hilos;
- 200 filas por tabla, sin ids repetidos ni valores cruzados;
- presencia de las 200 entradas del índice y offsets que apuntan a la fila correcta;
- que una recuperación posterior del WAL no duplique filas.

Compilar desde la raíz del proyecto con MinGW-w64:

```powershell
g++ -std=c++17 -pthread tests\test_concurrency.cpp src\query\executor.cpp src\parser\parser.cpp src\parser\ast.cpp src\storage\table.cpp src\index\HashIndex.cpp src\storage\WAL.cpp -o build\test_concurrency.exe
New-Item -ItemType Directory -Force build\concurrency-run\storage
Push-Location build\concurrency-run
..\test_concurrency.exe
Pop-Location
```

Ejecuta la prueba desde un directorio dedicado: limpia `conc_a.db`, `conc_a.idx`, `conc_b.db` y `conc_b.idx` en el directorio de trabajo actual y utiliza `storage\wal.log` allí. Un resultado exitoso termina con `RESULTADO: OK` y código de salida `0`.
