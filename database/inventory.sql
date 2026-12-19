CREATE DATABASE IF NOT EXISTS inventory_db;
USE inventory_db;

CREATE TABLE IF NOT EXISTS MainManagement (
    id INT AUTO_INCREMENT PRIMARY KEY,
    username VARCHAR(50) NOT NULL UNIQUE,
    password_hex VARCHAR(100) NOT NULL
);

CREATE TABLE IF NOT EXISTS suppliers (
    Supplier_id INT PRIMARY KEY,
    Name VARCHAR(50) NOT NULL,
    Contact VARCHAR(10) NOT NULL,
    Email VARCHAR(50) NOT NULL,
    Address VARCHAR(250) NOT NULL
);

CREATE TABLE IF NOT EXISTS products (
    Product_id INT PRIMARY KEY,
    Name VARCHAR(50) NOT NULL,
    Category VARCHAR(50) NOT NULL,
    Price DECIMAL(10,2) NOT NULL CHECK (Price >= 0),
    Quantity INT NOT NULL DEFAULT 0 CHECK (Quantity >= 0),
    Reorder_level INT NOT NULL DEFAULT 0 CHECK (Reorder_level >= 0),
    Supplier_id INT NOT NULL,
    FOREIGN KEY (Supplier_id) REFERENCES suppliers(Supplier_id)
);
CREATE TABLE IF NOT EXISTS stock_movements (
    Movement_id INT AUTO_INCREMENT PRIMARY KEY,
    Product_id INT NOT NULL,
    Movement_type ENUM('IN', 'OUT', 'MOVE') NOT NULL DEFAULT 'IN',
    Quantity INT NOT NULL CHECK (Quantity > 0),
    From_loc VARCHAR(100) NOT NULL,
    To_loc VARCHAR(100) NOT NULL,
    Created_at TIMESTAMP DEFAULT CURRENT_TIMESTAMP,
    CONSTRAINT fk_stock_product
        FOREIGN KEY (Product_id) REFERENCES products(Product_id)
);