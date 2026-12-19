#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <mysql.h>

extern MYSQL *conn;
extern char currentUser[51];
extern void readLine(char str[], int size);
extern void writeLog(char message[]);
extern void trim(char str[]);

/* ================================================================
   DATA STRUCTURES (only these two are used in the Product module)

   1. Linked list : stores the real product data (struct Product)
   2. BST         : each tree node points to a product in the list.
                    Used for fast search and sorted (inorder) display.
   ================================================================ */

struct Product
{
    int Product_id;
    char Name[51];
    char Category[51];
    double Price;
    int Quantity;
    int Reorder_level;
    int Supplier_id; // foreign key -> suppliers(Supplier_id)
    struct Product *next;
};

struct ProductNode
{
    struct Product *data;
    struct ProductNode *left;
    struct ProductNode *right;
};

/* ================================================================
   INPUT HELPERS
   ================================================================ */

/*
 * readProductInt:
 *   Displays prompt, reads a line, trims whitespace, and parses a base-10
 *   whole number between 0 and 2000000000. Stores the result in *value.
 *   Returns 1 if valid, 0 if empty, non-numeric, or out of range.
 */
int readProductInt(const char *prompt, int *value)
{
    char buffer[50];
    char *end;

    printf("%s", prompt);
    readLine(buffer, sizeof(buffer));
    trim(buffer);

    if (buffer[0] == '\0')
        return 0;

    long n = strtol(buffer, &end, 10);

    if (*end != '\0' || n < 0 || n > 2000000000)
        return 0;

    *value = (int)n;
    return 1;
}

/*
 * askProductInt:
 *   Repeatedly prompts the user via readProductInt until a valid whole
 *   number >= 0 is entered, storing the result in *value.
 */
void askProductInt(const char *prompt, int *value)
{
    while (!readProductInt(prompt, value))
        printf("Invalid input! Enter a whole number (0 or more).\n");
}

/*
 * askProductPrice:
 *   Repeatedly prompts the user until a valid floating-point price in the
 *   range [0, 99999999.99] is entered, storing the result in *value.
 */
void askProductPrice(const char *prompt, double *value)
{
    char buffer[50];
    char *end;

    while (1)
    {
        printf("%s", prompt);
        readLine(buffer, sizeof(buffer));
        trim(buffer);

        double p = strtod(buffer, &end);

        if (buffer[0] != '\0' && *end == '\0' && p >= 0 && p <= 99999999.99)
        {
            *value = p;
            return;
        }

        printf("Invalid price! Enter a non-negative number.\n");
    }
}

/*
 * askProductText:
 *   Repeatedly prompts the user until a non-empty trimmed string of at most
 *   maxLen characters is entered, then copies it into dest.
 */
void askProductText(const char *prompt, char *dest, size_t maxLen)
{
    char buffer[300];

    while (1)
    {
        printf("%s", prompt);
        readLine(buffer, sizeof(buffer));
        trim(buffer);

        if (strlen(buffer) == 0)
        {
            printf("This field cannot be empty!\n");
            continue;
        }

        if (strlen(buffer) > maxLen)
        {
            printf("Too long! Maximum %lu characters.\n", (unsigned long)maxLen);
            continue;
        }

        strcpy(dest, buffer);
        return;
    }
}

/* ================================================================
   BINARY SEARCH TREE (ordered by Product_id)
   ================================================================ */

/*
 * bstInsert:
 *   Recursively inserts an already-allocated node into the BST ordered by
 *   Product_id (smaller IDs go left, larger or equal go right).
 *   Returns the (possibly updated) root of the subtree.
 */
struct ProductNode *bstInsert(struct ProductNode *root, struct ProductNode *node)
{
    if (root == NULL)
        return node;

    if (node->data->Product_id < root->data->Product_id)
        root->left = bstInsert(root->left, node);
    else
        root->right = bstInsert(root->right, node);

    return root;
}

/*
 * bstSearch:
 *   Iteratively searches the BST for a product with the given id.
 *   Returns a pointer to the matching struct Product, or NULL if not found.
 */
struct Product *bstSearch(struct ProductNode *root, int id)
{
    while (root != NULL)
    {
        if (id == root->data->Product_id)
            return root->data;

        if (id < root->data->Product_id)
            root = root->left;
        else
            root = root->right;
    }
    return NULL;
}

/*
 * bstMin:
 *   Walks left down the subtree to find and return the node with the
 *   smallest Product_id. (Caller must ensure root is not NULL.)
 */
struct ProductNode *bstMin(struct ProductNode *root)
{
    while (root->left != NULL)
        root = root->left;
    return root;
}

/*
 * bstDelete:
 *   Recursively removes and frees the BST node matching id (handling 0, 1,
 *   or 2 children via the inorder successor). Only frees the tree node; the
 *   underlying struct Product is freed separately from the linked list.
 *   Returns the updated root of the subtree.
 */
struct ProductNode *bstDelete(struct ProductNode *root, int id)
{
    if (root == NULL)
        return NULL;

    if (id < root->data->Product_id)
    {
        root->left = bstDelete(root->left, id);
    }
    else if (id > root->data->Product_id)
    {
        root->right = bstDelete(root->right, id);
    }
    else
    {
        // Case 1 and 2: zero or one child
        if (root->left == NULL)
        {
            struct ProductNode *child = root->right;
            free(root);
            return child;
        }
        if (root->right == NULL)
        {
            struct ProductNode *child = root->left;
            free(root);
            return child;
        }

        // Case 3: two children. Take the next bigger ID, then delete that one.
        struct ProductNode *next = bstMin(root->right);
        root->data = next->data;
        root->right = bstDelete(root->right, next->data->Product_id);
    }

    return root;
}

/*
 * bstInorderPrint:
 *   Performs an inorder traversal (left, root, right) to print all products
 *   as formatted table rows sorted by Product_id, incrementing *count for
 *   each product printed.
 */
void bstInorderPrint(struct ProductNode *root, int *count)
{
    if (root == NULL)
        return;

    bstInorderPrint(root->left, count);

    printf("%-6d | %-20.20s | %-15.15s | %9.2f | %5d | %7d | %8d\n",
           root->data->Product_id,
           root->data->Name,
           root->data->Category,
           root->data->Price,
           root->data->Quantity,
           root->data->Reorder_level,
           root->data->Supplier_id);
    (*count)++;

    bstInorderPrint(root->right, count);
}

/*
 * freeProductBST:
 *   Recursively frees every node in the BST using postorder traversal
 *   (children before parent). Does not free the struct Product records.
 */
void freeProductBST(struct ProductNode *root)
{
    if (root == NULL)
        return;

    freeProductBST(root->left);
    freeProductBST(root->right);
    free(root);
}

/* ================================================================
   LINKED LIST
   ================================================================ */

/*
 * freeProductList:
 *   Traverses the product linked list, frees every struct Product node,
 *   and sets *head to NULL.
 */
void freeProductList(struct Product **head)
{
    struct Product *curr = *head;

    while (curr != NULL)
    {
        struct Product *next = curr->next;
        free(curr);
        curr = next;
    }
    *head = NULL;
}

/*
 * removeProductFromList:
 *   Searches the linked list for the exact node pointer target, unlinks it
 *   (updating *head if it is the first node), and frees its memory.
 *   Does nothing if target is not found in the list.
 */
void removeProductFromList(struct Product **head, struct Product *target)
{
    struct Product *curr = *head;
    struct Product *prev = NULL;

    while (curr != NULL && curr != target)
    {
        prev = curr;
        curr = curr->next;
    }

    if (curr == NULL)
        return;

    if (prev == NULL)
        *head = curr->next;
    else
        prev->next = curr->next;

    free(curr);
}

/* ================================================================
   LOAD FROM DATABASE (runs once, when the Product Menu opens)
   ================================================================ */

/*
 * loadProductsFromDB:
 *   Queries all rows from the products MySQL table and populates both the
 *   linked list (*head) and the BST (*root). On database or allocation
 *   failure, frees any partial data and returns 0. Returns 1 on success.
 */
int loadProductsFromDB(struct Product **head, struct ProductNode **root)
{
    MYSQL_RES *result;
    MYSQL_ROW row;

    *head = NULL;
    *root = NULL;

    if (mysql_query(conn,
                    "SELECT Product_id, Name, Category, Price, Quantity, "
                    "Reorder_level, Supplier_id FROM products"))
    {
        printf("Database Error: %s\n", mysql_error(conn));
        return 0;
    }

    result = mysql_store_result(conn);
    if (result == NULL)
    {
        printf("Database Error: %s\n", mysql_error(conn));
        return 0;
    }

    while ((row = mysql_fetch_row(result)) != NULL)
    {
        struct Product *p = (struct Product *)malloc(sizeof(struct Product));
        struct ProductNode *node = (struct ProductNode *)malloc(sizeof(struct ProductNode));

        if (p == NULL || node == NULL)
        {
            printf("Memory Allocation Failed!\n");
            free(p);
            free(node);
            mysql_free_result(result);
            freeProductBST(*root);
            freeProductList(head);
            *root = NULL;
            return 0;
        }

        p->Product_id = row[0] ? atoi(row[0]) : 0;
        snprintf(p->Name, sizeof(p->Name), "%s", row[1] ? row[1] : "");
        snprintf(p->Category, sizeof(p->Category), "%s", row[2] ? row[2] : "");
        p->Price = row[3] ? atof(row[3]) : 0.0;
        p->Quantity = row[4] ? atoi(row[4]) : 0;
        p->Reorder_level = row[5] ? atoi(row[5]) : 0;
        p->Supplier_id = row[6] ? atoi(row[6]) : 0;

        // add to the front of the linked list
        p->next = *head;
        *head = p;

        // add to the tree
        node->data = p;
        node->left = NULL;
        node->right = NULL;
        *root = bstInsert(*root, node);
    }

    mysql_free_result(result);
    return 1;
}

/* ================================================================
   MENU FUNCTIONS
   ================================================================ */

/*
 * AddProduct:
 *   Prompts for a unique positive Product ID and product details, inserts
 *   the product into the MySQL products table first (reporting FK error 1452
 *   if Supplier_id does not exist), and on success adds it to the linked
 *   list and BST and logs the action.
 */
void AddProduct(struct Product **head, struct ProductNode **root)
{
    int id;
    MYSQL_STMT *stmt;
    MYSQL_BIND param[7];

    printf("\n================================\n");
    printf("        ADD NEW PRODUCT         \n");
    printf("================================\n");

    if (!readProductInt("Enter Product ID: ", &id) || id <= 0)
    {
        printf("Invalid Product ID! Enter a positive whole number.\n");
        return;
    }

    if (bstSearch(*root, id) != NULL)
    {
        printf("Product with ID %d already exists!\n", id);
        return;
    }

    struct Product *p = (struct Product *)malloc(sizeof(struct Product));
    struct ProductNode *node = (struct ProductNode *)malloc(sizeof(struct ProductNode));

    if (p == NULL || node == NULL)
    {
        printf("Memory Allocation Failed!\n");
        free(p);
        free(node);
        return;
    }

    p->Product_id = id;
    askProductText("Enter Product Name (max 50): ", p->Name, 50);
    askProductText("Enter Category (max 50): ", p->Category, 50);
    askProductPrice("Enter Price: ", &p->Price);
    askProductInt("Enter Quantity: ", &p->Quantity);
    askProductInt("Enter Reorder Level: ", &p->Reorder_level);

    while (!readProductInt("Enter Supplier ID: ", &p->Supplier_id) || p->Supplier_id <= 0)
        printf("Invalid input! Enter a positive whole number.\n");

    stmt = mysql_stmt_init(conn);
    if (stmt == NULL)
    {
        printf("Database Statement Initialization Failed!\n");
        free(p);
        free(node);
        return;
    }

    const char *query =
        "INSERT INTO products "
        "(Product_id, Name, Category, Price, Quantity, Reorder_level, Supplier_id) "
        "VALUES (?, ?, ?, ?, ?, ?, ?)";

    if (mysql_stmt_prepare(stmt, query, (unsigned long)strlen(query)))
    {
        printf("Query Error: %s\n", mysql_stmt_error(stmt));
        mysql_stmt_close(stmt);
        free(p);
        free(node);
        return;
    }

    memset(param, 0, sizeof(param));

    param[0].buffer_type = MYSQL_TYPE_LONG;
    param[0].buffer = (char *)&p->Product_id;

    param[1].buffer_type = MYSQL_TYPE_STRING;
    param[1].buffer = p->Name;
    param[1].buffer_length = (unsigned long)strlen(p->Name);

    param[2].buffer_type = MYSQL_TYPE_STRING;
    param[2].buffer = p->Category;
    param[2].buffer_length = (unsigned long)strlen(p->Category);

    param[3].buffer_type = MYSQL_TYPE_DOUBLE;
    param[3].buffer = (char *)&p->Price;

    param[4].buffer_type = MYSQL_TYPE_LONG;
    param[4].buffer = (char *)&p->Quantity;

    param[5].buffer_type = MYSQL_TYPE_LONG;
    param[5].buffer = (char *)&p->Reorder_level;

    param[6].buffer_type = MYSQL_TYPE_LONG;
    param[6].buffer = (char *)&p->Supplier_id;

    if (mysql_stmt_bind_param(stmt, param) || mysql_stmt_execute(stmt))
    {
        // 1452 = foreign key failed (this Supplier ID does not exist)
        if (mysql_stmt_errno(stmt) == 1452)
            printf("Supplier ID %d does not exist! Add the supplier first.\n", p->Supplier_id);
        else
            printf("Insert Error: %s\n", mysql_stmt_error(stmt));

        mysql_stmt_close(stmt);
        free(p);
        free(node);
        return;
    }

    mysql_stmt_close(stmt);

    // Database succeeded, so now update the local list and tree
    p->next = *head;
    *head = p;

    node->data = p;
    node->left = NULL;
    node->right = NULL;
    *root = bstInsert(*root, node);

    char logMsg[150];
    snprintf(logMsg, sizeof(logMsg), "User '%s' added product ID %d (%s).",
             currentUser, p->Product_id, p->Name);
    writeLog(logMsg);

    printf("\nProduct Added Successfully!\n");
}

/*
 * UpdateProductPrice:
 *   Looks up a product by ID in the BST, prompts for a new valid price,
 *   updates the MySQL products table, and on success updates the local
 *   product's Price and logs the action.
 */
void UpdateProductPrice(struct ProductNode *root)
{
    int id;
    double newPrice;
    MYSQL_STMT *stmt;
    MYSQL_BIND param[2];

    printf("\n================================\n");
    printf("      UPDATE PRODUCT PRICE      \n");
    printf("================================\n");

    if (root == NULL)
    {
        printf("No products available to update.\n");
        return;
    }

    if (!readProductInt("Enter Product ID to update: ", &id))
    {
        printf("Invalid Product ID!\n");
        return;
    }

    struct Product *p = bstSearch(root, id);
    if (p == NULL)
    {
        printf("Product with ID %d not found!\n", id);
        return;
    }

    printf("Product       : %s\n", p->Name);
    printf("Current Price : %.2f\n", p->Price);

    askProductPrice("Enter New Price: ", &newPrice);

    stmt = mysql_stmt_init(conn);
    if (stmt == NULL)
    {
        printf("Database Statement Initialization Failed!\n");
        return;
    }

    const char *query = "UPDATE products SET Price = ? WHERE Product_id = ?";

    if (mysql_stmt_prepare(stmt, query, (unsigned long)strlen(query)))
    {
        printf("Query Error: %s\n", mysql_stmt_error(stmt));
        mysql_stmt_close(stmt);
        return;
    }

    memset(param, 0, sizeof(param));

    param[0].buffer_type = MYSQL_TYPE_DOUBLE;
    param[0].buffer = (char *)&newPrice;

    param[1].buffer_type = MYSQL_TYPE_LONG;
    param[1].buffer = (char *)&id;

    if (mysql_stmt_bind_param(stmt, param) || mysql_stmt_execute(stmt))
    {
        printf("Update Error: %s\n", mysql_stmt_error(stmt));
        mysql_stmt_close(stmt);
        return;
    }

    mysql_stmt_close(stmt);

    // Database succeeded, so update the local copy
    p->Price = newPrice;

    char logMsg[150];
    snprintf(logMsg, sizeof(logMsg), "User '%s' updated price of product ID %d (%s).",
             currentUser, p->Product_id, p->Name);
    writeLog(logMsg);

    printf("\nProduct Price Updated Successfully!\n");
}

/*
 * DeleteProduct:
 *   Looks up a product by ID in the BST, deletes it from the MySQL products
 *   table, logs the deletion, and then removes it from the BST before
 *   unlinking and freeing the struct Product from the linked list.
 */
void DeleteProduct(struct Product **head, struct ProductNode **root)
{
    int id;
    MYSQL_STMT *stmt;
    MYSQL_BIND param[1];

    printf("\n================================\n");
    printf("         DELETE PRODUCT         \n");
    printf("================================\n");

    if (*root == NULL)
    {
        printf("No products available to delete.\n");
        return;
    }

    if (!readProductInt("Enter Product ID to delete: ", &id))
    {
        printf("Invalid Product ID!\n");
        return;
    }

    struct Product *p = bstSearch(*root, id);
    if (p == NULL)
    {
        printf("Product with ID %d not found!\n", id);
        return;
    }

    stmt = mysql_stmt_init(conn);
    if (stmt == NULL)
    {
        printf("Database Statement Initialization Failed!\n");
        return;
    }

    const char *query = "DELETE FROM products WHERE Product_id = ?";

    if (mysql_stmt_prepare(stmt, query, (unsigned long)strlen(query)))
    {
        printf("Query Error: %s\n", mysql_stmt_error(stmt));
        mysql_stmt_close(stmt);
        return;
    }

    memset(param, 0, sizeof(param));
    param[0].buffer_type = MYSQL_TYPE_LONG;
    param[0].buffer = (char *)&id;

    if (mysql_stmt_bind_param(stmt, param) || mysql_stmt_execute(stmt))
    {
        printf("Delete Error: %s\n", mysql_stmt_error(stmt));
        mysql_stmt_close(stmt);
        return;
    }

    mysql_stmt_close(stmt);

    char logMsg[150];
    snprintf(logMsg, sizeof(logMsg), "User '%s' deleted product ID %d (%s).",
             currentUser, p->Product_id, p->Name);
    writeLog(logMsg);

    // Database succeeded, so remove from the tree first, then free from the list
    *root = bstDelete(*root, id);
    removeProductFromList(head, p);

    printf("\nProduct Deleted Successfully!\n");
}

/*
 * SearchProductById:
 *   Prompts for a Product ID, searches the local BST (without querying the
 *   database), and displays all details of the product if found.
 */
void SearchProductById(struct ProductNode *root)
{
    int id;

    printf("\n================================\n");
    printf("       SEARCH PRODUCT BY ID     \n");
    printf("================================\n");

    if (root == NULL)
    {
        printf("No products available.\n");
        return;
    }

    if (!readProductInt("Enter Product ID to search: ", &id))
    {
        printf("Invalid Product ID!\n");
        return;
    }

    struct Product *p = bstSearch(root, id);
    if (p == NULL)
    {
        printf("Product with ID %d not found!\n", id);
        return;
    }

    printf("\n--------------------------------\n");
    printf("Product ID    : %d\n", p->Product_id);
    printf("Name          : %s\n", p->Name);
    printf("Category      : %s\n", p->Category);
    printf("Price         : %.2f\n", p->Price);
    printf("Quantity      : %d\n", p->Quantity);
    printf("Reorder Level : %d\n", p->Reorder_level);
    printf("Supplier ID   : %d\n", p->Supplier_id);
    printf("--------------------------------\n");
}

/*
 * DisplayAllProducts:
 *   Displays all products in a formatted table sorted by ascending
 *   Product_id using inorder traversal of the local BST (no database call),
 *   followed by the total product count.
 */
void DisplayAllProducts(struct ProductNode *root)
{
    printf("\n====================================================================================\n");
    printf("                                   ALL PRODUCTS                                     \n");
    printf("====================================================================================\n");

    if (root == NULL)
    {
        printf("No products found.\n");
        return;
    }

    printf("%-6s | %-20s | %-15s | %9s | %5s | %7s | %8s\n",
           "ID", "Name", "Category", "Price", "Qty", "Reorder", "Supplier");
    printf("------------------------------------------------------------------------------------\n");

    int count = 0;
    bstInorderPrint(root, &count);

    printf("------------------------------------------------------------------------------------\n");
    printf("Total Products: %d\n", count);
}

/*
 * ProductMenu:
 *   Entry point for the Product Management module. Checks the database
 *   connection, loads all products into the linked list and BST once, runs
 *   the interactive menu loop, and frees both local structures on exit
 *   without modifying the database.
 */
void ProductMenu()
{
    int choice = -1;
    struct Product *head = NULL;      // linked list
    struct ProductNode *root = NULL;  // binary search tree

    if (conn == NULL)
    {
        printf("Database is not connected!\n");
        return;
    }

    if (!loadProductsFromDB(&head, &root))
    {
        printf("Unable to load products from database!\n");
        return;
    }

    do
    {
        printf("\n================================\n");
        printf("        PRODUCT MANAGEMENT      \n");
        printf("================================\n");
        printf("1. Add New Product\n");
        printf("2. Update Product Price\n");
        printf("3. Delete Product\n");
        printf("4. Search Product By ID\n");
        printf("5. Display All Products\n");
        printf("0. Exit to Main Menu\n");
        printf("================================\n");

        if (!readProductInt("Enter Your Choice: ", &choice))
            choice = -1;

        system("cls");

        switch (choice)
        {
        case 1:
            AddProduct(&head, &root);
            break;
        case 2:
            UpdateProductPrice(root);
            break;
        case 3:
            DeleteProduct(&head, &root);
            break;
        case 4:
            SearchProductById(root);
            break;
        case 5:
            DisplayAllProducts(root);
            break;
        case 0:
            printf("\nReturning to Main Menu...\n");
            break;
        default:
            printf("\nInvalid Choice\n");
            break;
        }
    } while (choice != 0);

    // Free only the local copies. The database is NOT touched.
    freeProductBST(root);
    freeProductList(&head);
}