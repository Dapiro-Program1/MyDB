# Motor de base de datos ligero

## Descripción del proyecto

MyDB es un proyecto experimental que implementa un motor de base de datos ligero en C++, enfocado en el aprendizaje de estructuras de datos, manejo de archivos y ejecución de consultas básicas en un entorno similar a SQL.

## Objetivo del proyecto

El objetivo principal es desarrollar un sistema que soporte operaciones CRUD
(Create, Read, Update, Delete), permitiendo la persistencia estructurada en el disco y ofreciendo una interfaz de línea de comandos (CLI) para ejecutar consultas básicas.

## Alcance MVP(Mínimo producto viable)

- Definir un formato de almacenamiento en archivos binarios (.db).
- Implementar operaciones CRUD básicas sobre tablas.
- Crear un parser simple para comandos SQL reducidos (CREATE, INSERT, SELECT, DELETE).
- Diseñar un sistema de índices básico para optimizar consultas.
- Desarrollar una CLI que permita la interacción con la base de datos.

## Lista de features

- **Soporte CRUD completo:** Permite crear, leer, actualizar y eliminar registros de manera estructurada.
- **Persistencia en disco:** Los datos se almacenan de forma permanente en archivos locales (formato binario o texto).
- **Interfaz CLI (Command Line Interface):** El motor puede recibir comandos SQL básicos desde la terminal.
- **Parser de sentencias SQL:** Interpreta comandos como `SELECT`, `INSERT`, `UPDATE` y `DELETE`.
- **Módulo de almacenamiento (Storage Engine):** Gestiona los archivos de tablas y los índices asociados.
- **Sistema de índices simple:** Permite búsquedas más rápidas mediante estructuras tipo árbol o hash.
- **Gestión de transacciones básica:** Asegura la integridad de los datos en operaciones concurrentes.
- **Arquitectura modular:** Dividido en componentes (CLI, Parser, Executor, Storage, Index) para facilitar la mantenibilidad.

## Tecnologías usadas

- **C/C++:** Extensión necesaria para ejecutar el código de c++ y utilizar las librerías de C y C++.
- **MinGW-w64:** Compilador moderno de GCC para traducir el código .CPP a un ejecutable .exe(Necesario ya que VS code no trae compilador de C++).
- **Code Runner:** Permitirá ejecutar el código más rápido.

## Instalación y funcionamiento

1. Descarga MinGW-w64 en el siguiente link "https://www.mingw-w64.org/downloads/"(Más específicamente la versión "MSYS2", para mayor profundización consultar el siguiente link "https://www.youtube.com/watch?v=bvNDbo347b8").

2. Agregar MinGW-w64 al path del sistema. Abrir el **Explorador de archivos** y copiar la ruta de la carpeta bin como se muestra en el siguiente ejemplo:
    ```makefile
    C:\mingw64\bin
3. En Windows:
    - Presiona **Inicio** → escribe “Editar las variables de entorno del sistema”.

    - Abre la ventana, luego clic en “Variables de entorno…”.

    - En la sección “Variables del sistema”, selecciona Path → Editar.

    - Clic en Nuevo, y pega la ruta:
    ```makefile
    C:\mingw64\bin
    ```
    - Finalmente seleccionas Aceptar todo y cierras la ventana de variables de entorno.

4. Para verificar que todo está instalado correctamente vamos a la terminal (CMD o PowerShell) y ejecutamos el siguiente comando:
```bash
    g++ --version
```

5. Crea el task.json, ejecuta el comando **Ctrl + Shift + P** que te enviará a **Configure Default Build Task** y una vez ahí elige **C/C++: g++.exe build active file** y ya se habrá definido la versión de C++ con la que se trabajará el código.

6. Después, VScode generará el el archivo task.json en la carpeta donde hayas colocado el código main.cpp y en ese archivo .json deberás ajustar la siguiente linea de código:
```json
"args": ["-std=c++17", "-g", "${file}", "-o", "${fileDirname}\\$fileBasenameNoExtension}.exe"]
```
Así se garantizará que VScode siempre compile con C++17

## Estado del proyecto (Sprint actual)

**Estado:** Sprint 10 — Tests, benchmarks, documentación y demo

La prueba de concurrencia está en [tests/test_concurrency.cpp](tests/test_concurrency.cpp) y el modelo de bloqueo está documentado en [docs/concurrency.md](docs/concurrency.md).