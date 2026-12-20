# Inventory & Stock Management System

![Language](https://img.shields.io/badge/Language-C-00599C?style=flat-square&logo=c&logoColor=white)
![Database](https://img.shields.io/badge/Database-MySQL-4479A1?style=flat-square&logo=mysql&logoColor=white)
![Platform](https://img.shields.io/badge/Platform-Windows-0078D6?style=flat-square&logo=windows&logoColor=white)
![Focus](https://img.shields.io/badge/DSA-Linked%20List%20%7C%20BST%20%7C%20Stack%20%7C%20Merge%20Sort-2EA44F?style=flat-square)

A console-based **Inventory & Stock Management System** written in **C** that combines core **Data Structures & Algorithms** with persistent **MySQL** storage. Each module loads data into an appropriate in-memory data structure, keeps the database and local structures synchronized using **MySQL prepared statements** and **transactions**, and frees all dynamically allocated memory cleanly on exit.

---

## Table of Contents

- [Features](#features)
- [Data Structures & Algorithms](#data-structures--algorithms)
- [Project Structure](#project-structure)
- [System Architecture](#system-architecture)
- [Database Schema](#database-schema)
- [Prerequisites](#prerequisites)
- [Setup & Installation](#setup--installation)
- [Usage Guide](#usage-guide)
- [Audit Logging](#audit-logging)
- [Security Notes](#security-notes)
- [Collaborators](#collaborators)
- [Future Improvements](#future-improvements)

---

## Features

### 1. Authentication & Environment Configuration (`src/MainManagement.c`)
- Loads database credentials from `src/.env` (`DB_HOST`, `DB_USER`, `DB_PASSWORD`, `DB_NAME`, `DB_PORT`).
- Automatically prompts **first-time user registration** if the `MainManagement` table is empty.
- Authenticates returning users via **MySQL prepared statements**.
- Provides shared utilities across all modules: `readLine()`, `trim()`, `clearInput()`, and `writeLog()`.

### 2. Product Management (`src/Product.c`)
- Stores product records in a **Singly Linked List** and indexes them with a **Binary Search Tree (BST)**.
- Add new products (validated against positive IDs, non-negative price/quantity/reorder level, and valid supplier foreign key).
- Update product price.
- Delete products.
- Search products by `Product_id` using fast BST lookup.
- Display all products sorted in ascending order of `Product_id` using **BST inorder traversal**.

### 3. Supplier Management (`src/Supplier.c`)
- Maintains suppliers in a **Sorted Singly Linked List** (ascending `Supplier_id`).
- Add, display, search, update, and delete suppliers.
- Supports partial updates — leaving a field blank preserves its current value.
- Updates MySQL first (via prepared statements) and modifies the in-memory list only on success.

### 4. Stock Management (`src/Stock.c`)
- Manages stock movements using a **LIFO Stack implemented with a Singly Linked List**.
- **Stock In (Receive):** Increases product quantity and logs an `IN` movement.
- **Stock Out (Issue):** Validates sufficient stock, decreases quantity, logs an `OUT` movement, and prints real-time alerts when stock reaches **0** or drops **below the reorder level**.
- **Stock Move (Transfer):** Records internal warehouse transfers (`From_loc` → `To_loc`) with case-insensitive duplicate-location checks and zero net change to total product quantity.
- **Undo Last Stock:** Reverses the most recent movement (top of stack) safely using an atomic MySQL transaction (`START TRANSACTION` / `COMMIT` / `ROLLBACK`).
- **Movement History:** Displays all stock movements newest-first directly from the in-memory stack.

### 5. Reports Module (`src/Report.c`)
- Read-only module (never modifies the database).
- Loads products into a **Singly Linked List** and sorts them with a stable **Merge Sort** (`O(n log n)`).
- **Low Stock Report:** Products with `Quantity < Reorder_level`, sorted by **lowest quantity first**.
- **View Quantity Report:** All products sorted by **ascending `Product_id`**.
- **Total Inventory Value:** Each product's value (`Price × Quantity`), sorted by **highest total value first**, followed by the **Grand Total Inventory Value (Rs.)**.

---

## Data Structures & Algorithms

| Module | Data Structure / Algorithm | Purpose | Time Complexity |
| --- | --- | --- | --- |
| **Product** | Singly Linked List + Binary Search Tree (BST) | Linked list stores product data; BST enables fast lookup and sorted inorder display | Search/Insert: `O(log n)` avg (`O(n)` worst) · Display: `O(n)` |
| **Supplier** | Sorted Singly Linked List | Stores suppliers in ascending `Supplier_id` order | Search/Insert/Delete: `O(n)` · Display: `O(n)` |
| **Stock** | Stack (using Singly Linked List) | Keeps latest movement on top for newest-first history and LIFO undo | Push/Pop (Undo): `O(1)` · History: `O(n)` |
| **Report** | Singly Linked List + Merge Sort | Stable sorting by Quantity, Product ID, or Total Value | Sort: `O(n log n)` · Report Display: `O(n)` |

---

## Project Structure

```text
Inventory-Stock-Management-System/
├── database/
│   └── inventory.sql        # MySQL database and table schema
├── src/
│   ├── .env                 # Local DB config (gitignored; create manually)
│   ├── MainManagement.c     # DB connection, .env loader, auth, logging & input helpers
│   ├── Product.c            # Product CRUD (Linked List + BST)
│   ├── Supplier.c           # Supplier CRUD (Sorted Linked List)
│   ├── Stock.c              # Stock movements & undo (Stack via Linked List)
│   └── Report.c             # Read-only reports (Linked List + Merge Sort)
├── main.c                   # Application entry point & main menu loop
├── logs.txt                 # Generated runtime audit log (gitignored)
├── .gitignore
└── README.md
```

> **Note:** `main.c` directly `#include`s the `.c` module files inside `src/`, so compiling `main.c` builds the entire project as a single compilation unit.

---

## System Architecture

```mermaid
flowchart TD
    Main["main.c (Entry Point & Main Menu)"]
    Auth["MainManagement.c - Auth, .env Loader, Logger, Helpers"]
    Product["Product.c - Linked List + BST"]
    Supplier["Supplier.c - Sorted Linked List"]
    Stock["Stock.c - Stack (Linked List)"]
    Report["Report.c - Linked List + Merge Sort"]
    DB[("MySQL: inventory_db")]
    Log["logs.txt"]

    Main --> Auth
    Auth --> DB
    Auth --> Log
    Main --> Product
    Main --> Supplier
    Main --> Stock
    Main --> Report
    Product <--> DB
    Supplier <--> DB
    Stock <--> DB
    DB -. "Read-only SELECT" .-> Report
    Product --> Log
    Supplier --> Log
    Stock --> Log
```

---

## Database Schema

Schema file: [`database/inventory.sql`](database/inventory.sql)

```mermaid
erDiagram
    MainManagement {
        INT id PK "AUTO_INCREMENT"
        VARCHAR username UK "VARCHAR(50), NOT NULL"
        VARCHAR password_hex "VARCHAR(100), NOT NULL"
    }

    suppliers {
        INT Supplier_id PK
        VARCHAR Name "VARCHAR(50), NOT NULL"
        VARCHAR Contact "VARCHAR(10), NOT NULL"
        VARCHAR Email "VARCHAR(50), NOT NULL"
        VARCHAR Address "VARCHAR(250), NOT NULL"
    }

    products {
        INT Product_id PK
        VARCHAR Name "VARCHAR(50), NOT NULL"
        VARCHAR Category "VARCHAR(50), NOT NULL"
        DECIMAL Price "DECIMAL(10,2), CHECK >= 0"
        INT Quantity "DEFAULT 0, CHECK >= 0"
        INT Reorder_level "DEFAULT 0, CHECK >= 0"
        INT Supplier_id FK "REFERENCES suppliers"
    }

    stock_movements {
        INT Movement_id PK "AUTO_INCREMENT"
        INT Product_id FK "REFERENCES products"
        ENUM Movement_type "IN, OUT, MOVE"
        INT Quantity "CHECK > 0"
        VARCHAR From_loc "VARCHAR(100), NOT NULL"
        VARCHAR To_loc "VARCHAR(100), NOT NULL"
        TIMESTAMP Created_at "DEFAULT CURRENT_TIMESTAMP"
    }

    suppliers ||--o{ products : "supplies"
    products ||--o{ stock_movements : "tracks"
```

---

## Prerequisites

- **OS:** Windows (uses `_putenv_s` and `system("cls")`)
- **Compiler:** GCC (MinGW-w64) or compatible C compiler
- **Database:** MySQL Server 8.x (or compatible version)
- **Library:** MySQL C Connector (`libmysql` / `mysql.h`)

---

## Setup & Installation

### 1. Clone the Repository

```bash
git clone https://github.com/BETA-CO/Inventory-Stock-Management-System.git
cd Inventory-Stock-Management-System
```

### 2. Create the Database

Run the schema script in MySQL:

```bash
mysql -u root -p < database/inventory.sql
```

Or open `database/inventory.sql` in **MySQL Workbench** and execute it.

### 3. Configure Environment Variables

Create a file at `src/.env` (this file is already listed in `.gitignore`) with your MySQL credentials:

```env
DB_HOST=127.0.0.1
DB_USER=root
DB_PASSWORD=your_mysql_password
DB_NAME=inventory_db
DB_PORT=3306
```

### 4. Compile

Replace the MySQL paths below with the location of your MySQL Server / Connector C installation:

```bash
gcc main.c -o main.exe -I"C:\Program Files\MySQL\MySQL Server 8.0\include" -L"C:\Program Files\MySQL\MySQL Server 8.0\lib" -lmysql
```

> **Tip:** If Windows reports a missing `libmysql.dll` when running `main.exe`, copy `libmysql.dll` from MySQL's `lib` folder into the project root (next to `main.exe`) or add the MySQL `lib` folder to your system `PATH`.

### 5. Run

```bash
./main.exe
```

On the first run (when `MainManagement` has no users), you will be prompted to register an account. Subsequent runs go directly to the Login screen.

---

## Usage Guide

After logging in, the **Main Menu** offers:

```text
1. Product Menu
2. Supplier Menu
3. Stock Menu
4. View Reports
0. Exit
```

<details>
<summary><b>Product Menu</b></summary>

1. Add New Product
2. Update Product Price
3. Delete Product
4. Search Product By ID
5. Display All Products
0. Exit to Main Menu

</details>

<details>
<summary><b>Supplier Menu</b></summary>

1. Add New Supplier
2. Display All Suppliers
3. Search Supplier By ID
4. Delete Supplier By ID
5. Update Supplier By ID *(press Enter to keep existing field value)*
0. Back to Main Menu

</details>

<details>
<summary><b>Stock Menu</b></summary>

1. Stock In (Receive)
2. Stock Out (Issue) *(alerts on low stock or zero stock)*
3. Stock Move (Transfer) *(between two different locations)*
4. Undo Last Stock *(atomic rollback of the top movement)*
5. Display Stock Movement History *(newest first)*
0. Exit to Main Menu

</details>

<details>
<summary><b>Report Menu</b></summary>

1. Low Stock Report *(lowest quantity first)*
2. View Quantity Report *(ascending Product ID)*
3. Total Inventory Value *(highest total value first + grand total)*
0. Exit to Main Menu

</details>

> **Recommended order for fresh setups:** Add at least one **Supplier** before adding **Products** (since `products.Supplier_id` references `suppliers.Supplier_id`). Likewise, a **Product** must exist before recording **Stock Movements**.

---

## Audit Logging

Important actions are automatically appended with timestamps to `logs.txt` (gitignored):

```text
[2026-12-20 19:15:02] Database Connected Successfully!
[2026-12-20 19:15:18] User 'admin' logged in successfully!
[2026-12-20 19:16:04] User 'admin' added supplier ID 1 (Acme Corp).
[2026-12-20 19:17:40] User 'admin' IN ID 1 (Product 101, Qty 50).
[2026-12-20 19:18:12] User 'admin' undid Movement ID 1 (IN, Product 101, Qty 50).
```

---

## Security Notes

- **SQL Injection Protection:** All parameterized reads and writes use **MySQL prepared statements** (`MYSQL_STMT` / `MYSQL_BIND`).
- **Secrets Hygiene:** `src/.env`, compiled binaries (`*.exe`, `*.o`), and `logs.txt` are excluded via `.gitignore`.
- **Academic Password Handling:** `convertToHex()` encodes passwords as hexadecimal for demonstration purposes. For production use, replace it with a salted cryptographic password hash such as **Argon2** or **bcrypt**.

---

## Collaborators

| Name | GitHub | Contribution |
| --- | --- | --- |
| **Rohit Ganji** | [@BETA-CO](https://github.com/BETA-CO) | Project Setup, Auth & Environment (`MainManagement.c`), Supplier Module (`Supplier.c`), Integration, Review & Testing |
| **Dev Shrivastav** | [@devshrivastavvv](https://github.com/devshrivastavvv) | Product Module (`Product.c`) & `products` schema integration |
| **Kimaya.K** | [@kimayark18-cyber](https://github.com/kimayark18-cyber) | Stock Module (`Stock.c`) & `stock_movements` schema |
| **Ishika Patil** | [@ishiverse](https://github.com/ishiverse) | Report Module (`Report.c`) — View Quantity & Total Inventory Value Reports |
| **Apeksha** | [@apekshaedits](https://github.com/apekshaedits) | Report Module (`Report.c`) — Low Stock Report |

---

## Future Improvements

- Replace hex password encoding with a secure salted hash (bcrypt / Argon2).
- Add multi-user roles (Admin / Staff) and password change / logout flows.
- Support cross-platform builds (Linux/macOS) using standard `setenv()` and portable screen clearing.
- Export reports (`Low Stock`, `Quantity`, `Inventory Value`) to CSV files.
- Add product search by name and category filters.
- Prevent deleting suppliers/products gracefully with clearer foreign-key guidance.
