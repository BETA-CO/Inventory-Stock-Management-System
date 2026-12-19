#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <mysql.h>

#define MAX_LOC 100

extern MYSQL *conn;
extern char currentUser[51];
extern void readLine(char str[], int size);
extern void writeLog(char message[]);
extern void trim(char str[]);


/* ================================================================
   DATA STRUCTURE (Stack implemented using a singly linked list)

   Each node represents one stock movement record loaded from or
   written to the MySQL `stock_movements` table. The top of the
   stack always holds the most recent movement so that history
   displays newest-first and undo pops in LIFO order.
   ================================================================ */

struct StockMovement
{
    int Movement_id;            /* Primary key from stock_movements table */
    int Product_id;             /* Foreign key -> products(Product_id) */
    char Movement_type[10];     /* Movement type: "IN", "OUT", or "MOVE" */
    int Quantity;               /* Number of units moved (always > 0) */
    char From_loc[MAX_LOC];     /* Source location ("-" for IN/OUT) */
    char To_loc[MAX_LOC];       /* Destination location ("-" for IN/OUT) */
    struct StockMovement *next; /* Pointer to the previous movement below */
};

/* ================================================================
   INPUT HELPERS
   ================================================================ */

/*
 * readStockInt:
 *   Displays a prompt, reads a line of input, trims whitespace, and parses
 *   it as a non-negative base-10 integer (0 to 2,000,000,000).
 *
 *   Parameters:
 *     prompt - Message shown to the user before reading input.
 *     value  - Output pointer where the parsed integer is stored.
 *   Returns:
 *     1 if the input is a valid whole number in range, 0 otherwise.
 *   Why it is important:
 *     Prevents crashes and invalid state caused by letters, empty input,
 *     negative numbers, or integer overflow (unlike raw scanf).
 */
static int readStockInt(const char *prompt, int *value)
{
    char buffer[64];
    char *end;

    printf("%s", prompt);
    readLine(buffer, sizeof(buffer));
    trim(buffer);

    if (buffer[0] == '\0')
        return 0;

    long n = strtol(buffer, &end, 10);
    if (*end != '\0' || n < 0 || n > 2000000000L)
        return 0;

    *value = (int)n;
    return 1;
}

/*
 * askStockPositiveInt:
 *   Repeatedly prompts the user via readStockInt until a whole number
 *   strictly greater than 0 is entered.
 *
 *   Parameters:
 *     prompt - Message shown to the user on each attempt.
 *     value  - Output pointer where the valid positive integer is stored.
 *   Why it is important:
 *     Product IDs and stock movement quantities must always be positive
 *     (> 0), so this centralizes that validation across all stock actions.
 */
static void askStockPositiveInt(const char *prompt, int *value)
{
    while (!readStockInt(prompt, value) || *value <= 0)
        printf("Invalid input! Enter a whole number greater than 0.\n");
}

/*
 * askStockText:
 *   Repeatedly prompts the user for a text string, trims whitespace, and
 *   ensures it is non-empty and does not exceed maxLen characters.
 *
 *   Parameters:
 *     prompt - Message shown to the user on each attempt.
 *     dest   - Destination buffer that receives the validated string.
 *     maxLen - Maximum allowed number of characters (excluding '\0').
 *   Why it is important:
 *     Protects fixed-size buffers and MySQL VARCHAR(100) location columns
 *     from empty values or length overflows during stock transfers.
 */
static void askStockText(const char *prompt, char *dest, size_t maxLen)
{
    char buffer[MAX_LOC * 2];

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

/*
 * equalsIgnoreCase:
 *   Compares two C strings character by character without regard to
 *   uppercase or lowercase letters.
 *
 *   Parameters:
 *     a - First null-terminated string.
 *     b - Second null-terminated string.
 *   Returns:
 *     1 if both strings match case-insensitively, 0 otherwise.
 *   Why it is important:
 *     Stops users from moving stock between the same location written
 *     with different casing (e.g., "RackA" and "racka").
 */
static int equalsIgnoreCase(const char *a, const char *b)
{
    while (*a && *b)
    {
        if (tolower((unsigned char)*a) != tolower((unsigned char)*b))
            return 0;
        a++;
        b++;
    }
    return *a == '\0' && *b == '\0';
}

/* ================================================================
   STACK OPERATIONS (Linked List)
   ================================================================ */

/*
 * pushStockMovement:
 *   Allocates a new StockMovement node on the heap, populates all of its
 *   fields, and links it onto the top of the local stack.
 *
 *   Parameters:
 *     top     - Address of the stack's top pointer (struct StockMovement **).
 *     movId   - Movement ID assigned by MySQL AUTO_INCREMENT.
 *     prodId  - ID of the product involved in the movement.
 *     type    - Movement type string ("IN", "OUT", or "MOVE").
 *     qty     - Quantity of units moved.
 *     fromLoc - Source location string ("-" for IN/OUT).
 *     toLoc   - Destination location string ("-" for IN/OUT).
 *   Why it is important:
 *     Keeps the in-memory stack in sync with the database so history and
 *     undo operations work locally without re-querying the whole table.
 */
static void pushStockMovement(struct StockMovement **top, int movId, int prodId,
                              const char *type, int qty, const char *fromLoc,
                              const char *toLoc)
{
    struct StockMovement *node = (struct StockMovement *)malloc(sizeof(struct StockMovement));
    if (node == NULL)
    {
        printf("Memory Allocation Failed!\n");
        return;
    }

    node->Movement_id = movId;
    node->Product_id = prodId;
    snprintf(node->Movement_type, sizeof(node->Movement_type), "%s", type);
    node->Quantity = qty;
    snprintf(node->From_loc, sizeof(node->From_loc), "%s", fromLoc);
    snprintf(node->To_loc, sizeof(node->To_loc), "%s", toLoc);
    node->next = *top;
    *top = node;
}

/*
 * popStockMovement:
 *   Removes the top node from the local stack, optionally copies its data
 *   into outNode, and frees its allocated memory.
 *
 *   Parameters:
 *     top     - Address of the stack's top pointer.
 *     outNode - Optional pointer to copy the popped node into (can be NULL).
 *   Returns:
 *     1 if a node was popped, 0 if the stack was already empty.
 *   Why it is important:
 *     Implements LIFO removal so UndoLastStock removes the latest movement
 *     locally right after reversing it in MySQL, without leaking memory.
 */
static int popStockMovement(struct StockMovement **top, struct StockMovement *outNode)
{
    if (*top == NULL)
        return 0;

    struct StockMovement *temp = *top;
    if (outNode != NULL)
        *outNode = *temp;

    *top = temp->next;
    free(temp);
    return 1;
}

/*
 * freeStockStack:
 *   Walks the entire linked-list stack, frees every dynamically allocated
 *   node, and resets *top to NULL.
 *
 *   Parameters:
 *     top - Address of the stack's top pointer.
 *   Why it is important:
 *     Prevents memory leaks when exiting the Stock Menu while leaving all
 *     persisted records safely untouched in MySQL.
 */
static void freeStockStack(struct StockMovement **top)
{
    struct StockMovement *curr = *top;
    while (curr != NULL)
    {
        struct StockMovement *next = curr->next;
        free(curr);
        curr = next;
    }
    *top = NULL;
}

/* ================================================================
   DATABASE HELPERS
   ================================================================ */

/*
 * loadStockMovementsFromDB:
 *   Queries all rows from the `stock_movements` table ordered oldest to
 *   newest (Movement_id ASC) and pushes each row onto the local stack.
 *
 *   Parameters:
 *     top - Address of the stack's top pointer to populate.
 *   Returns:
 *     1 if loading succeeded, 0 if the DB is disconnected or a query failed.
 *   Why it is important:
 *     Pushing ascending rows places the newest movement at the top of the
 *     LIFO stack so display shows latest-first and undo targets the latest
 *     entry immediately when entering the Stock Menu.
 */
static int loadStockMovementsFromDB(struct StockMovement **top)
{
    *top = NULL;

    if (conn == NULL)
    {
        printf("Database is not connected!\n");
        return 0;
    }

    const char *query =
        "SELECT Movement_id, Product_id, Movement_type, Quantity, From_loc, To_loc "
        "FROM stock_movements ORDER BY Movement_id ASC";

    if (mysql_query(conn, query) != 0)
    {
        printf("Database Error: %s\n", mysql_error(conn));
        return 0;
    }

    MYSQL_RES *result = mysql_store_result(conn);
    if (result == NULL)
    {
        printf("Database Error: %s\n", mysql_error(conn));
        return 0;
    }

    MYSQL_ROW row;
    while ((row = mysql_fetch_row(result)) != NULL)
    {
        int movId = row[0] ? atoi(row[0]) : 0;
        int prodId = row[1] ? atoi(row[1]) : 0;
        const char *type = row[2] ? row[2] : "IN";
        int qty = row[3] ? atoi(row[3]) : 0;
        const char *fromLoc = row[4] ? row[4] : "";
        const char *toLoc = row[5] ? row[5] : "";

        pushStockMovement(top, movId, prodId, type, qty, fromLoc, toLoc);
    }

    mysql_free_result(result);
    return 1;
}

/*
 * getProductStockInfoInDB:
 *   Uses a prepared statement to look up a product's current Quantity and
 *   Reorder_level from the `products` table by Product_id.
 *
 *   Parameters:
 *     productId  - ID of the product to look up.
 *     outQty     - Optional output pointer for current Quantity (can be NULL).
 *     outReorder - Optional output pointer for Reorder_level (can be NULL).
 *   Returns:
 *     1 if the product exists and values were fetched, 0 otherwise.
 *   Why it is important:
 *     Verifies the product exists before any movement, prevents issuing more
 *     stock than available, and lets StockOut trigger low/out-of-stock alerts.
 */
static int getProductStockInfoInDB(int productId, int *outQty, int *outReorder)
{
    MYSQL_STMT *stmt = mysql_stmt_init(conn);
    if (stmt == NULL)
        return 0;

    const char *query = "SELECT Quantity, Reorder_level FROM products WHERE Product_id = ?";
    if (mysql_stmt_prepare(stmt, query, (unsigned long)strlen(query)))
    {
        mysql_stmt_close(stmt);
        return 0;
    }

    MYSQL_BIND param[1];
    memset(param, 0, sizeof(param));
    param[0].buffer_type = MYSQL_TYPE_LONG;
    param[0].buffer = (char *)&productId;

    if (mysql_stmt_bind_param(stmt, param) ||
        mysql_stmt_execute(stmt) ||
        mysql_stmt_store_result(stmt))
    {
        mysql_stmt_close(stmt);
        return 0;
    }

    if (mysql_stmt_num_rows(stmt) == 0)
    {
        mysql_stmt_close(stmt);
        return 0;
    }

    int qty = 0, reorderLevel = 0;
    MYSQL_BIND res[2];
    memset(res, 0, sizeof(res));
    res[0].buffer_type = MYSQL_TYPE_LONG;
    res[0].buffer = (char *)&qty;
    res[1].buffer_type = MYSQL_TYPE_LONG;
    res[1].buffer = (char *)&reorderLevel;

    if (mysql_stmt_bind_result(stmt, res) || mysql_stmt_fetch(stmt) == MYSQL_NO_DATA)
    {
        mysql_stmt_close(stmt);
        return 0;
    }

    mysql_stmt_close(stmt);
    if (outQty != NULL)
        *outQty = qty;
    if (outReorder != NULL)
        *outReorder = reorderLevel;
    return 1;
}

/*
 * getProductQuantityInDB:
 *   Convenience wrapper around getProductStockInfoInDB that retrieves only
 *   a product's current Quantity when Reorder_level is not needed.
 *
 *   Parameters:
 *     productId - ID of the product to check.
 *     outQty    - Output pointer where the product's Quantity is stored.
 *   Returns:
 *     1 if the product exists and Quantity was fetched, 0 otherwise.
 *   Why it is important:
 *     Avoids duplicating the MySQL prepared-statement query across StockIn,
 *     StockMove, and UndoLastStock.
 */
static int getProductQuantityInDB(int productId, int *outQty)
{
    return getProductStockInfoInDB(productId, outQty, NULL);
}

/*
 * recordAndAdjustStock:
 *   Executes a MySQL transaction that inserts a new row into
 *   `stock_movements` and adjusts `products.Quantity` by deltaQty.
 *   Only after COMMIT succeeds does it push the movement onto the local
 *   stack and write an audit log entry.
 *
 *   Parameters:
 *     top       - Address of the local stack's top pointer.
 *     productId - ID of the product being updated.
 *     type      - Movement type: "IN", "OUT", or "MOVE".
 *     qty       - Positive quantity recorded in the movement history.
 *     deltaQty  - Signed change to products.Quantity (+qty, -qty, or 0).
 *     fromLoc   - Source location string ("-" for IN/OUT).
 *     toLoc     - Destination location string ("-" for IN/OUT).
 *   Returns:
 *     1 if the DB transaction, stack push, and log succeeded; 0 on failure.
 *   Why it is important:
 *     Guarantees atomicity: if either the insert or update fails, both are
 *     rolled back so the database and local stack never go out of sync.
 */
static int recordAndAdjustStock(struct StockMovement **top, int productId,
                               const char *type, int qty, int deltaQty,
                               const char *fromLoc, const char *toLoc)
{
    if (mysql_query(conn, "START TRANSACTION") != 0)
    {
        printf("Transaction Error: %s\n", mysql_error(conn));
        return 0;
    }

    MYSQL_STMT *stmt = mysql_stmt_init(conn);
    if (stmt == NULL)
    {
        mysql_query(conn, "ROLLBACK");
        return 0;
    }

    const char *insertQuery =
        "INSERT INTO stock_movements "
        "(Product_id, Movement_type, Quantity, From_loc, To_loc) "
        "VALUES (?, ?, ?, ?, ?)";

    if (mysql_stmt_prepare(stmt, insertQuery, (unsigned long)strlen(insertQuery)))
    {
        printf("Query Error: %s\n", mysql_stmt_error(stmt));
        mysql_stmt_close(stmt);
        mysql_query(conn, "ROLLBACK");
        return 0;
    }

    MYSQL_BIND param[5];
    memset(param, 0, sizeof(param));

    param[0].buffer_type = MYSQL_TYPE_LONG;
    param[0].buffer = (char *)&productId;

    param[1].buffer_type = MYSQL_TYPE_STRING;
    param[1].buffer = (char *)type;
    param[1].buffer_length = (unsigned long)strlen(type);

    param[2].buffer_type = MYSQL_TYPE_LONG;
    param[2].buffer = (char *)&qty;

    param[3].buffer_type = MYSQL_TYPE_STRING;
    param[3].buffer = (char *)fromLoc;
    param[3].buffer_length = (unsigned long)strlen(fromLoc);

    param[4].buffer_type = MYSQL_TYPE_STRING;
    param[4].buffer = (char *)toLoc;
    param[4].buffer_length = (unsigned long)strlen(toLoc);

    if (mysql_stmt_bind_param(stmt, param) || mysql_stmt_execute(stmt))
    {
        printf("Insert Error: %s\n", mysql_stmt_error(stmt));
        mysql_stmt_close(stmt);
        mysql_query(conn, "ROLLBACK");
        return 0;
    }

    int newMovId = (int)mysql_stmt_insert_id(stmt);
    mysql_stmt_close(stmt);

    stmt = mysql_stmt_init(conn);
    if (stmt == NULL)
    {
        mysql_query(conn, "ROLLBACK");
        return 0;
    }

    const char *updateQuery =
        "UPDATE products SET Quantity = Quantity + ? WHERE Product_id = ?";

    if (mysql_stmt_prepare(stmt, updateQuery, (unsigned long)strlen(updateQuery)))
    {
        printf("Query Error: %s\n", mysql_stmt_error(stmt));
        mysql_stmt_close(stmt);
        mysql_query(conn, "ROLLBACK");
        return 0;
    }

    MYSQL_BIND updParam[2];
    memset(updParam, 0, sizeof(updParam));

    updParam[0].buffer_type = MYSQL_TYPE_LONG;
    updParam[0].buffer = (char *)&deltaQty;

    updParam[1].buffer_type = MYSQL_TYPE_LONG;
    updParam[1].buffer = (char *)&productId;

    if (mysql_stmt_bind_param(stmt, updParam) || mysql_stmt_execute(stmt))
    {
        printf("Update Error: %s\n", mysql_stmt_error(stmt));
        mysql_stmt_close(stmt);
        mysql_query(conn, "ROLLBACK");
        return 0;
    }

    mysql_stmt_close(stmt);

    if (mysql_query(conn, "COMMIT") != 0)
    {
        printf("Commit Error: %s\n", mysql_error(conn));
        mysql_query(conn, "ROLLBACK");
        return 0;
    }

    pushStockMovement(top, newMovId, productId, type, qty, fromLoc, toLoc);

    char logMsg[220];
    if (strcmp(type, "MOVE") == 0)
    {
        snprintf(logMsg, sizeof(logMsg),
                 "User '%s' %s ID %d (Product %d, Qty %d, %s -> %s).",
                 currentUser, type, newMovId, productId, qty, fromLoc, toLoc);
    }
    else
    {
        snprintf(logMsg, sizeof(logMsg),
                 "User '%s' %s ID %d (Product %d, Qty %d).",
                 currentUser, type, newMovId, productId, qty);
    }
    writeLog(logMsg);

    printf("\n%s Recorded Successfully! (Movement ID: %d)\n", type, newMovId);
    return 1;
}

/* ================================================================
   STOCK MENU OPERATIONS
   ================================================================ */

/*
 * StockIn:
 *   Handles receiving new stock for an existing product. Prompts for
 *   Product ID and Quantity, stores "-" for both locations, increases
 *   products.Quantity, records an "IN" movement in MySQL, and pushes it
 *   onto the local stack.
 *
 *   Parameters:
 *     top - Address of the local stack's top pointer.
 *   Why it is important:
 *     Tracks incoming inventory accurately in both product stock levels
 *     and movement history with full undo support.
 */
void StockIn(struct StockMovement **top)
{
    int productId = 0, qty = 0, currentQty = 0;

    printf("\n================================\n");
    printf("        STOCK IN (RECEIVE)      \n");
    printf("================================\n");

    askStockPositiveInt("Enter Product ID: ", &productId);
    if (!getProductQuantityInDB(productId, &currentQty))
    {
        printf("Product with ID %d does not exist!\n", productId);
        return;
    }

    askStockPositiveInt("Enter Quantity to receive: ", &qty);

    recordAndAdjustStock(top, productId, "IN", qty, qty, "-", "-");
}

/*
 * StockOut:
 *   Handles issuing/removing stock for an existing product. Fetches the
 *   product's Quantity and Reorder_level, verifies enough stock exists,
 *   records an "OUT" movement with "-" for locations, decreases Quantity,
 *   and prints an alert if remaining stock hits 0 or drops below reorder.
 *
 *   Parameters:
 *     top - Address of the local stack's top pointer.
 *   Why it is important:
 *     Prevents negative stock quantities, records every outgoing issue, and
 *     warns the user immediately when inventory is low or completely finished.
 */
void StockOut(struct StockMovement **top)
{
    int productId = 0, qty = 0, currentQty = 0, reorderLevel = 0;

    printf("\n================================\n");
    printf("         STOCK OUT (ISSUE)      \n");
    printf("================================\n");

    askStockPositiveInt("Enter Product ID: ", &productId);
    if (!getProductStockInfoInDB(productId, &currentQty, &reorderLevel))
    {
        printf("Product with ID %d does not exist!\n", productId);
        return;
    }

    printf("Available Quantity: %d\n", currentQty);
    askStockPositiveInt("Enter Quantity to issue: ", &qty);

    if (qty > currentQty)
    {
        printf("Insufficient stock! Only %d available.\n", currentQty);
        return;
    }

    if (recordAndAdjustStock(top, productId, "OUT", qty, -qty, "-", "-"))
    {
        int remainingQty = currentQty - qty;
        if (remainingQty == 0)
        {
            printf("ALERT: Stock finished! (Product ID: %d, Remaining Quantity: 0)\n", productId);
        }
        else if (remainingQty < reorderLevel)
        {
            printf("ALERT: Stock about to finish! (Product ID: %d, Remaining Quantity: %d, Reorder Level: %d)\n",
                   productId, remainingQty, reorderLevel);
        }
    }
}

/*
 * StockMove:
 *   Handles transferring stock of an existing product between two different
 *   locations. Prompts for Product ID, Quantity, From Location, and To
 *   Location, validates they differ (case-insensitively), and records a
 *   "MOVE" movement with deltaQty = 0 (total product quantity unchanged).
 *
 *   Parameters:
 *     top - Address of the local stack's top pointer.
 *   Why it is important:
 *     Maintains an audit trail of internal warehouse relocations without
 *     erroneously adding to or subtracting from overall product quantity.
 */
void StockMove(struct StockMovement **top)
{
    int productId = 0, qty = 0, currentQty = 0;
    char fromLoc[MAX_LOC], toLoc[MAX_LOC];

    printf("\n================================\n");
    printf("       STOCK MOVE (TRANSFER)    \n");
    printf("================================\n");

    askStockPositiveInt("Enter Product ID: ", &productId);
    if (!getProductQuantityInDB(productId, &currentQty))
    {
        printf("Product with ID %d does not exist!\n", productId);
        return;
    }

    askStockPositiveInt("Enter Quantity to move: ", &qty);
    askStockText("From Location (max 99): ", fromLoc, MAX_LOC - 1);
    askStockText("To Location (max 99): ", toLoc, MAX_LOC - 1);

    if (equalsIgnoreCase(fromLoc, toLoc))
    {
        printf("From Location and To Location cannot be the same!\n");
        return;
    }

    recordAndAdjustStock(top, productId, "MOVE", qty, 0, fromLoc, toLoc);
}

/*
 * UndoLastStock:
 *   Reverses the most recent stock movement on top of the local stack.
 *   Calculates the opposite quantity change (-qty for IN, +qty for OUT,
 *   0 for MOVE), ensures stock won't go negative, runs a MySQL transaction
 *   to update products.Quantity and delete the row from stock_movements,
 *   pops the node locally, and logs the undo action.
 *
 *   Parameters:
 *     top - Address of the local stack's top pointer.
 *   Why it is important:
 *     Lets users safely roll back mistaken stock entries while keeping the
 *     database and local stack strictly consistent.
 */
void UndoLastStock(struct StockMovement **top)
{
    printf("\n================================\n");
    printf("       UNDO LAST STOCK MOVE     \n");
    printf("================================\n");

    if (*top == NULL)
    {
        printf("No stock movement in local stack to undo.\n");
        return;
    }

    struct StockMovement last = **top;
    int deltaQty = 0;

    if (strcmp(last.Movement_type, "IN") == 0)
        deltaQty = -last.Quantity;
    else if (strcmp(last.Movement_type, "OUT") == 0)
        deltaQty = last.Quantity;
    else
        deltaQty = 0;

    int currentQty = 0;
    if (!getProductQuantityInDB(last.Product_id, &currentQty))
    {
        printf("Cannot undo: Product ID %d not found in DB.\n", last.Product_id);
        return;
    }

    if (currentQty + deltaQty < 0)
    {
        printf("Cannot undo Movement ID %d: would make stock negative.\n", last.Movement_id);
        return;
    }

    if (mysql_query(conn, "START TRANSACTION") != 0)
    {
        printf("Transaction Error: %s\n", mysql_error(conn));
        return;
    }

    MYSQL_STMT *stmt = mysql_stmt_init(conn);
    if (stmt == NULL)
    {
        mysql_query(conn, "ROLLBACK");
        return;
    }

    const char *updQuery =
        "UPDATE products SET Quantity = Quantity + ? WHERE Product_id = ?";

    if (mysql_stmt_prepare(stmt, updQuery, (unsigned long)strlen(updQuery)))
    {
        mysql_stmt_close(stmt);
        mysql_query(conn, "ROLLBACK");
        return;
    }

    MYSQL_BIND updParam[2];
    memset(updParam, 0, sizeof(updParam));
    updParam[0].buffer_type = MYSQL_TYPE_LONG;
    updParam[0].buffer = (char *)&deltaQty;
    updParam[1].buffer_type = MYSQL_TYPE_LONG;
    updParam[1].buffer = (char *)&last.Product_id;

    if (mysql_stmt_bind_param(stmt, updParam) || mysql_stmt_execute(stmt))
    {
        printf("Undo Update Error: %s\n", mysql_stmt_error(stmt));
        mysql_stmt_close(stmt);
        mysql_query(conn, "ROLLBACK");
        return;
    }
    mysql_stmt_close(stmt);

    stmt = mysql_stmt_init(conn);
    if (stmt == NULL)
    {
        mysql_query(conn, "ROLLBACK");
        return;
    }

    const char *delQuery = "DELETE FROM stock_movements WHERE Movement_id = ?";
    if (mysql_stmt_prepare(stmt, delQuery, (unsigned long)strlen(delQuery)))
    {
        mysql_stmt_close(stmt);
        mysql_query(conn, "ROLLBACK");
        return;
    }

    MYSQL_BIND delParam[1];
    memset(delParam, 0, sizeof(delParam));
    delParam[0].buffer_type = MYSQL_TYPE_LONG;
    delParam[0].buffer = (char *)&last.Movement_id;

    if (mysql_stmt_bind_param(stmt, delParam) || mysql_stmt_execute(stmt))
    {
        printf("Undo Delete Error: %s\n", mysql_stmt_error(stmt));
        mysql_stmt_close(stmt);
        mysql_query(conn, "ROLLBACK");
        return;
    }
    mysql_stmt_close(stmt);

    if (mysql_query(conn, "COMMIT") != 0)
    {
        mysql_query(conn, "ROLLBACK");
        return;
    }

    popStockMovement(top, NULL);

    char logMsg[220];
    snprintf(logMsg, sizeof(logMsg),
             "User '%s' undid Movement ID %d (%s, Product %d, Qty %d).",
             currentUser, last.Movement_id, last.Movement_type,
             last.Product_id, last.Quantity);
    writeLog(logMsg);

    printf("Undid Movement ID %d (%s, Qty %d) successfully!\n",
           last.Movement_id, last.Movement_type, last.Quantity);
}

/*
 * DisplayStockMovementHistory:
 *   Traverses the local linked-list stack from top to bottom and prints
 *   all stock movements in a formatted table (newest movement first),
 *   followed by the total count. Does not query MySQL.
 *
 *   Parameters:
 *     top - Pointer to the top node of the local stock movement stack.
 *   Why it is important:
 *     Gives users a fast, readable audit log directly from local memory
 *     without unnecessary database reads.
 */
void DisplayStockMovementHistory(struct StockMovement *top)
{
    printf("\n================================================================================\n");
    printf("                            STOCK MOVEMENT HISTORY                              \n");
    printf("================================================================================\n");

    if (top == NULL)
    {
        printf("No stock movements recorded.\n");
        return;
    }

    printf("%-6s | %-8s | %-6s | %5s | %-20s | %-20s\n",
           "MovID", "ProdID", "Type", "Qty", "From", "To");
    printf("--------------------------------------------------------------------------------\n");

    int count = 0;
    struct StockMovement *curr = top;
    while (curr != NULL)
    {
        printf("%-6d | %-8d | %-6s | %5d | %-20.20s | %-20.20s\n",
               curr->Movement_id, curr->Product_id, curr->Movement_type,
               curr->Quantity, curr->From_loc, curr->To_loc);
        count++;
        curr = curr->next;
    }

    printf("--------------------------------------------------------------------------------\n");
    printf("Total Movements: %d\n", count);
}

/*
 * StockMenu:
 *   Entry point for the Stock Management module (called from main.c).
 *   Verifies the database connection, loads all stock movements into a
 *   local stack, runs the interactive menu loop until the user chooses 0,
 *   and frees the local stack before returning to the main menu.
 *
 *   Why it is important:
 *     Manages the full lifecycle of the module's local stack memory and
 *     connects all stock operations under one clean user interface.
 */
void StockMenu(void)
{
    int choice = -1;
    struct StockMovement *top = NULL;

    if (conn == NULL)
    {
        printf("Database is not connected!\n");
        return;
    }

    if (!loadStockMovementsFromDB(&top))
    {
        printf("Unable to load stock movements from database!\n");
        return;
    }

    do
    {
        printf("\n================================\n");
        printf("        STOCK MANAGEMENT        \n");
        printf("================================\n");
        printf("1. Stock In (Receive)\n");
        printf("2. Stock Out (Issue)\n");
        printf("3. Stock Move (Transfer)\n");
        printf("4. Undo Last Stock\n");
        printf("5. Display Stock Movement History\n");
        printf("0. Exit to Main Menu\n");
        printf("================================\n");

        if (!readStockInt("Enter Your Choice: ", &choice))
            choice = -1;

        system("cls");

        switch (choice)
        {
        case 1:
            StockIn(&top);
            break;
        case 2:
            StockOut(&top);
            break;
        case 3:
            StockMove(&top);
            break;
        case 4:
            UndoLastStock(&top);
            break;
        case 5:
            DisplayStockMovementHistory(top);
            break;
        case 0:
            printf("\nReturning to Main Menu...\n");
            break;
        default:
            printf("\nInvalid Choice\n");
            break;
        }
    } while (choice != 0);

    freeStockStack(&top);
}