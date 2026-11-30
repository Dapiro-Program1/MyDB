# 🗃️ Especificación de Archivos del Motor de Base de Datos Ligero (MyDB)

## 1. Descripción general

**MyDB** almacena la información de todas las tablas en un único archivo binario con extensión `.db`.  
Este archivo actúa como el "almacén físico" de los datos, y está diseñado para ser simple, rápido y comprensible.

El objetivo de esta especificación es definir **cómo se estructuran los datos dentro del archivo**, de modo que el sistema pueda realizar operaciones CRUD (Create, Read, Update, Delete) con persistencia en disco.

---

## 2. Organización general del archivo `.db`

El archivo se divide en **tres secciones principales**:

| Sección | Descripción | Tamaño |
|----------|--------------|--------|
| **Header** | Información general del archivo (versión, número de tablas, ubicación de páginas, checksum) | 128 bytes fijos |
| **Directory (Directorio de Tablas)** | Lista de las tablas registradas, con sus nombres y posición en el archivo | Variable |
| **Data Pages (Páginas de Datos)** | Contienen los registros de cada tabla. Cada página tiene un tamaño fijo de 4096 bytes (4 KB). | Múltiplos de 4 KB |

---

## 3. Estructura del archivo (vista conceptual)

+------------------------------------------------------------------------+

| Header (128 bytes) |

+------------------------------------------------------------------------+

| Directory: lista de tablas |

| ├── Tabla "users" → Page 1 (offset 0x0080) |

| ├── Tabla "products" → Page 10 (offset 0xA000) |

| └── ... |

+------------------------------------------------------------------------+

| Page 1: Data de "users" (4 KB) |

| Page 2: Data de "users" (continuación si es necesario) |

| Page 3: Data de "products" |

| ... |

+------------------------------------------------------------------------+


---

## 4. Formato del Header

| Campo | Tipo de dato | Tamaño (bytes) | Descripción |
|--------|---------------|----------------|--------------|
| Magic Number | `char[4]` | 4 | Identificador del archivo ("MYDB") |
| Version | `uint8_t` | 1 | Versión del formato del archivo |
| Table Count | `uint16_t` | 2 | Número total de tablas registradas |
| Page Size | `uint16_t` | 2 | Tamaño de cada página (por defecto 4096 bytes) |
| Directory Offset | `uint32_t` | 4 | Dirección inicial del directorio de tablas |
| Reserved | `char[115]` | 115 | Espacio reservado para extensiones futuras |

**Total:** 128 bytes.

---

## 5. Formato del Directorio de Tablas

Cada entrada del directorio describe una tabla en el sistema.

| Campo | Tipo | Tamaño | Descripción |
|--------|------|--------|-------------|
| Table Name | `char[32]` | 32 bytes | Nombre de la tabla (ej. "users") |
| Page Start | `uint32_t` | 4 bytes | Offset de la primera página de la tabla |
| Record Count | `uint32_t` | 4 bytes | Número total de registros almacenados |
| Schema Length | `uint8_t` | 1 byte | Longitud del esquema (en bytes) |
| Schema Data | variable | Variable | Cadena JSON con el esquema de columnas |

Ejemplo de `Schema Data`:
```json
{"columns": ["id:INT", "name:TEXT", "age:INT"]}
```

---

## 6. Formato de una página de datos

Cada página representa un bloque de almacenamiento de tamaño fijo (4 KB).  
Las páginas se identifican con un **Page ID** y contienen **registros serializados**.

| Campo | Tipo | Tamaño | Descripción |
|--------|------|--------|-------------|
| Page ID | `uint32_t` | 4 bytes | Identificador único de la página |
| Record Count | `uint16_t` | 2 bytes | Número de registros almacenados |
| Free Space Offset | `uint16_t` | 2 bytes | Posición del primer byte libre dentro de la página |
| Record Slots | `uint16_t[]` | Variable | Punteros a cada registro (orden inverso al crecimiento del espacio libre) |
| Records Area | Variable | Variable | Registros serializados uno tras otro |

Ejemplo visual de la estructura de una página (renderizado correctamente en Markdown):

+--------------------------------------------------------------+

| Page Header (8 bytes) |

| ├── Page ID: 0001 |

| ├── Record Count: 3 |

| └── Free Space Offset: 0x0300 |

+--------------------------------------------------------------+

| Record Slot Directory (punteros) |

| [0x0FA0][0x0FC5][0x0FF2] |

+--------------------------------------------------------------+

| Records Area (serialización de los registros) |

| ├── Registro 1 → bytes[0x0FA0 - 0x0FC5] |

| ├── Registro 2 → bytes[0x0FC6 - 0x0FF1] |

| └── Registro 3 → bytes[0x0FF2 - ...] |

+--------------------------------------------------------------+

| Espacio libre (hasta 4096 bytes por página) |

+--------------------------------------------------------------+

---

## 7. Formato de un registro

Cada registro se almacena de forma **binaria serializada**, con una pequeña cabecera que facilita su lectura y actualización.

| Campo | Tipo | Tamaño | Descripción |
|--------|------|--------|-------------|
| Record Size | `uint16_t` | 2 bytes | Tamaño total del registro |
| Column Count | `uint8_t` | 1 byte | Número de columnas |
| Data | variable | Variable | Contenido de cada columna codificado secuencialmente |

### Ejemplo lógico
Tabla `users (id INT, name TEXT)`  
Registro: `(1, "Daniel")`

Serialización binaria (en bytes):

[0x09][0x02][0x01]["Daniel\0"]

- 0x09 → tamaño total del registro (9 bytes)
- 0x02 → número de columnas
- 0x01 → valor entero 1
- "Daniel\0" → cadena terminada en nulo

---

## 8. Ejemplo completo del flujo de escritura

1. Se ejecuta:
   ```sql
   CREATE TABLE users (id INT, name TEXT);
   INSERT INTO users VALUES (1, "Daniel");
   ```

2. Se actualiza el Directory con la nueva tabla users.

3. Se escribe el registro dentro de Page 1.

4. El archivo resultante se distribuye físicamente así:

+--------------------------------------------------------------+

| Header (128 bytes)                                           |

+--------------------------------------------------------------+

| Directory: lista de tablas                                   |

|  ├── Tabla "users" → Page 1 (offset 0x0080)                  |

|  ├── Tabla "products" → Page 10 (offset 0xA000)              |

|  └── ...                                                     |

+--------------------------------------------------------------+

| Page 1: Data de "users" (4 KB)                               |

| Page 2: Data de "users" (continuación si es necesario)       |

| Page 3: Data de "products"                                   |
| ...                                                          |

+--------------------------------------------------------------+

---

## 9. Extensiones futuras (planeadas)

| Característica | Descripción |
|--------|------|
|Índices B-Tree|Optimización de búsquedas por clave primaria|
|Write-Ahead Log (WAL)|Recuperación ante fallos y consistencia transaccional|
|Compresión de páginas|Reducción del tamaño físico del archivo|
|Concurrencia|Bloqueos a nivel de tabla/página para operaciones simultáneas|
|Motor SQL básico|Interpretación de comandos SELECT, UPDATE, DELETE|
|Cifrado opcional|Protección de datos sensibles mediante claves AES internas|