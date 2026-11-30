# Diseño del tamaño de página - Storage & FileManager

1. **Introducción**

    Este documento describe el diseño del tamaño de página que se utilizará en el motor de base de datos SQL desarrollado en C++.

    El objetivo de este documento es explicar la unidad de almacenamiento, su estructura interna y las decisiones técnicas relacionadas con la gestión de datos en disco.

---

2. **Selección del tamaño de página**

    2.1 **Decisión**

    Se usará un tamaño de página de:
    ```java
    Tamaño de página = 4096 bytes (4 KB)
    ```

    2.2 **Justificación**
    - Implementa eficiencia en lectura/escritura en la mayoría de sistemas de archivos.
    
    - Alineación con bloques típicos del sistema operativo.

    - Reducción de fragmentación interna.

    - Buen equilibrio entre overhead de metadatos y espacio útil.

    - Estándar de facto en motores de bases de datos educativos/livianos.

---

3. **Estructura interna de una página**

    La página se divide en varias secciones que controlan metadatos, almacenamiento de registros y espacio libre.

    3.1 **Layout general**
    ```sql
    +-----------------------+
    | Page Header           |  ← metadatos (tamaño fijo)
    +-----------------------+
    | Slot Directory        |  ← offsets de registros
    +-----------------------+
    | Free Space            |  ← aumenta/disminuye
    +-----------------------+
    | Records Area          |  ← registros almacenados
    +-----------------------+
    ```
---

4. **Diseño del Page Header**

    El encabezado contiene metadatos esenciales para interpretar el contenido de la página.

    | Campo | Tamaño | Descripción |
    |----------|--------------|--------|
    |pageID|4 B|Identificador único de página|
    |pageType|1 B|Tipo de página (data, index, free, etc.)|
    |recordCount|2 B|Cantidad de registros almacenados|
    |freeSpaceOffset|2 B|Offset donde inicia el espacio libre|
    |**Total sugerido**|**~32 B**|Reservado para expansión futura|

---

5. **Directorio de slot**

    Esta sección almacena punteros hacia los registros.
    Cada registro tiene una entrada en el slot directory.

    5.1 Tamaño del slot
    ```python
    Cada slot = 4 bytes (offset del registro)
    ```

---

6. **Área de registros**

    Los registros se almacenan dede el final de la página hacia atrás.
    Formato recomendado:

    ```mathematica
    Record Length (2 bytes)
    Record Data (variable)
    ```
    Este método permite registros de tamaño variable.

---

7. **Cálculo de capacidad por página**

    7.1 **Cálculo base**

    ```python
    PAGE_SIZE = 4096 bytes
    HEADER_SIZE = 32 bytes

    Espacio útil:
    4096 - 32 = 4064 bytes
    ```

    7.2 **Ejemplo con registros de 100 bytes**

    - Registro: 100 bytes
    - Slot: 4 bytes
    - Total por registro:  

    ```css
    4064 / 104 ≈ 39 registros por página
    ``` 

---

8. **Constantes y estructuras en C++**

    8.1 **Constantes**

    ```cpp
    constexpr uint32_t PAGE_SIZE = 4096;
    ```

    8.2 **PageHeader**

    ```cpp
    struct PageHeader {
    uint32_t pageID;
    uint8_t  pageType;
    uint16_t recordCount;
    uint16_t freeSpaceOffset;
    };
    ```

---

9. **Operaciones básicas esperadas (a implementar en FileManager)**

    - Leer una página desde el archivo
    - Escribir una página en el archivo
    - Crear una nueva página vacía
    - Actualizar metadatos (recordCount, freeSpaceOffset)
    - Insertar regsitros
    - Recuperar registros mediante el slot directory

---

10. **Conclusión**

    Este diseño define la base del formato de almacenamiento para el motor SQL. El tamaño de página, su estructura interna y los metadatos permiten implementar la gestión eficiente de registros, índices y operaciones de lectura/escritura mediante el FileManager.