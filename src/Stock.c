/*
Functions Required
1.StockIn();
2.StockOut();
3.StockMove();
4.DisplayStock();
5.UndoLastStock();
6.DisplayStockMovementHistory();
0.Exit to Main Menu

The Above Functions has to be completed only by Stack using Linkedlist and MySQl.
- You have to make your own Sql Table in database/inventory.sql folder (IT SHOULD NOT EFFECT THE EXISTING CODE).
- Entering your Menu Should fetch everything from the database and store it locally.
- Stock in, Stock Out, Stock Move, Undo Last Stock should happen in both Locally stored data and in mysql so that while we call.
for displaying the movement history or the display stock it will not fetch data from database and insted fetch it locally.
- For Displaying make sure that it looks like tabular format (Refer the product.c)
- Exiting your menu should free up the data stored locally but make sure it should not effect the database.
- Other than the above mentioned Functions if you want to create any other function for supporting those functions you can.
- Make sure to use WriteLog, readline, clearinput functions from the MainManagement.
- Add Comments above each function mentioning what does that particular function does and why it was important.

- For any Code refrence refer Product.c file and make sure to uncomment you function from main.c

IMPORTANT NOTE: DO NOT REMOVE THESE COMMENTS!!!
*/

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <mysql.h>

#define MAX_LOC 100

extern MYSQL *conn;
extern char currentUser[51];
extern void clearInput(void);
extern void readLine(char str[], int size);
extern void writeLog(char message[]);
extern void trim(char str[]);

typedef struct StockNode {
    int Movement_id;
    int Product_id;
    char Movement_type[10]; /* "IN", "OUT", "MOVE" */
    int Quantity;
    char From_loc[MAX_LOC];
    char To_loc[MAX_LOC];
    struct StockNode *next;
} StockNode;

static StockNode *stockTop = NULL;
static int stockLoaded = 0;

static int equalsIgnoreCase(const char *a, const char *b) {
    while (*a && *b) {
        if (tolower((unsigned char)*a) != tolower((unsigned char)*b)) {
            return 0;
        }
        a++;
        b++;
    }
    return *a == '\0' && *b == '\0';
}

static int parsePositiveInt(const char *buf, int *outVal) {
    if (buf == NULL || buf[0] == '\0') {
        return 0;
    }
    for (int i = 0; buf[i] != '\0'; i++) {
        if (!isdigit((unsigned char)buf[i])) {
            return 0;
        }
    }
    long val = strtol(buf, NULL, 10);
    if (val <= 0 || val > 2147483647L) {
        return 0;
    }
    *outVal = (int)val;
    return 1;
}

static StockNode* pushStockNode(StockNode *top, int movId, int prodId, const char *type,
                                int qty, const char *fromLoc, const char *toLoc) {
    StockNode *node = (StockNode *)malloc(sizeof(StockNode));
    if (node == NULL) {
        writeLog("Stock: malloc failed in pushStockNode");
        return top;
    }

    node->Movement_id = movId;
    node->Product_id = prodId;
    snprintf(node->Movement_type, sizeof(node->Movement_type), "%s", type);
    node->Quantity = qty;
    snprintf(node->From_loc, sizeof(node->From_loc), "%s", fromLoc);
    snprintf(node->To_loc, sizeof(node->To_loc), "%s", toLoc);
    node->next = top;
    return node;
}

void StockLoadFromDB(void) {
    if (conn == NULL || stockLoaded) {
        return;
    }

    const char *query =
        "SELECT Movement_id, Product_id, Movement_type, Quantity, From_loc, To_loc "
        "FROM stock_movements ORDER BY Movement_id ASC";

    if (mysql_query(conn, query) != 0) {
        writeLog("Stock: failed to fetch stock_movements from MySQL");
        return;
    }

    MYSQL_RES *res = mysql_store_result(conn);
    if (res == NULL) {
        return;
    }

    MYSQL_ROW row;
    while ((row = mysql_fetch_row(res)) != NULL) {
        int movId = row[0] ? atoi(row[0]) : 0;
        int prodId = row[1] ? atoi(row[1]) : 0;
        const char *type = row[2] ? row[2] : "IN";
        int qty = row[3] ? atoi(row[3]) : 0;
        const char *fromLoc = row[4] ? row[4] : "";
        const char *toLoc = row[5] ? row[5] : "";

        stockTop = pushStockNode(stockTop, movId, prodId, type, qty, fromLoc, toLoc);
    }

    mysql_free_result(res);
    stockLoaded = 1;
}

void StockFreeLocal(void) {
    StockNode *curr = stockTop;
    while (curr != NULL) {
        StockNode *next = curr->next;
        free(curr);
        curr = next;
    }
    stockTop = NULL;
    stockLoaded = 0;
}

static int productExistsInDB(int productId) {
    char query[256];
    snprintf(query, sizeof(query),
             "SELECT 1 FROM products WHERE Product_id = %d LIMIT 1", productId);

    if (mysql_query(conn, query) != 0) {
        return 0;
    }

    MYSQL_RES *res = mysql_store_result(conn);
    if (res == NULL) {
        return 0;
    }

    int exists = (mysql_num_rows(res) > 0);
    mysql_free_result(res);
    return exists;
}

void StockIn(void) {
    char buf[64];
    int productId = 0, qty = 0;
    char fromLoc[MAX_LOC], toLoc[MAX_LOC];

    if (conn == NULL) {
        printf("Database connection is not active.\n");
        return;
    }

    if (!stockLoaded) {
        StockLoadFromDB();
    }

    printf("\n--- Stock In (Receive) ---\n");

    printf("Enter Product ID: ");
    readLine(buf, sizeof(buf));
    trim(buf);
    if (!parsePositiveInt(buf, &productId)) {
        printf("Invalid Product ID! Enter a positive number.\n");
        return;
    }

    if (!productExistsInDB(productId)) {
        printf("Product ID %d does not exist in products table.\n", productId);
        return;
    }

    printf("Enter Quantity to receive: ");
    readLine(buf, sizeof(buf));
    trim(buf);
    if (!parsePositiveInt(buf, &qty)) {
        printf("Invalid Quantity! Must be greater than 0.\n");
        return;
    }

    printf("From Location (e.g., Supplier/Vendor): ");
    readLine(fromLoc, sizeof(fromLoc));
    trim(fromLoc);
    if (fromLoc[0] == '\0') {
        printf("From Location cannot be empty.\n");
        return;
    }

    printf("To Location (e.g., Warehouse): ");
    readLine(toLoc, sizeof(toLoc));
    trim(toLoc);
    if (toLoc[0] == '\0') {
        printf("To Location cannot be empty.\n");
        return;
    }

    if (equalsIgnoreCase(fromLoc, toLoc)) {
        printf("From Location and To Location cannot be the same.\n");
        return;
    }

    char escFrom[MAX_LOC * 2 + 1];
    char escTo[MAX_LOC * 2 + 1];
    mysql_real_escape_string(conn, escFrom, fromLoc, (unsigned long)strlen(fromLoc));
    mysql_real_escape_string(conn, escTo, toLoc, (unsigned long)strlen(toLoc));

    if (mysql_query(conn, "START TRANSACTION") != 0) {
        printf("Failed to start transaction: %s\n", mysql_error(conn));
        return;
    }

    char query[1024];
    snprintf(query, sizeof(query),
             "INSERT INTO stock_movements (Product_id, Movement_type, Quantity, From_loc, To_loc) "
             "VALUES (%d, 'IN', %d, '%s', '%s')",
             productId, qty, escFrom, escTo);

    if (mysql_query(conn, query) != 0) {
        printf("Failed to insert stock movement: %s\n", mysql_error(conn));
        mysql_query(conn, "ROLLBACK");
        return;
    }

    int newMovId = (int)mysql_insert_id(conn);

    snprintf(query, sizeof(query),
             "UPDATE products SET Quantity = Quantity + %d WHERE Product_id = %d",
             qty, productId);

    if (mysql_query(conn, query) != 0) {
        printf("Failed to update product quantity: %s\n", mysql_error(conn));
        mysql_query(conn, "ROLLBACK");
        return;
    }

    if (mysql_query(conn, "COMMIT") != 0) {
        printf("Failed to commit transaction: %s\n", mysql_error(conn));
        mysql_query(conn, "ROLLBACK");
        return;
    }

    stockTop = pushStockNode(stockTop, newMovId, productId, "IN", qty, fromLoc, toLoc);

    char logMsg[256];
    snprintf(logMsg, sizeof(logMsg),
             "User %s: StockIn Movement_id=%d Product_id=%d Qty=%d (%s -> %s)",
             currentUser[0] ? currentUser : "unknown", newMovId, productId, qty, fromLoc, toLoc);
    writeLog(logMsg);

    printf("Stock received successfully! Movement ID: %d | Product ID: %d | +%d\n",
           newMovId, productId, qty);
}

void DisplayStockMovementHistory(void) {
    if (!stockLoaded) {
        StockLoadFromDB();
    }

    printf("\n%-12s %-12s %-8s %-10s %-20s %-20s\n",
           "Mov_ID", "Prod_ID", "Type", "Qty", "From_Loc", "To_Loc");
    printf("--------------------------------------------------------------------------------\n");

    StockNode *curr = stockTop;
    if (curr == NULL) {
        printf("No stock movements in local stack.\n");
        return;
    }

    while (curr != NULL) {
        printf("%-12d %-12d %-8s %-10d %-20s %-20s\n",
               curr->Movement_id, curr->Product_id, curr->Movement_type,
               curr->Quantity, curr->From_loc, curr->To_loc);
        curr = curr->next;
    }
}

void StockOut(void) {
    printf("StockOut() is handled by teammate.\n");
}

void StockMove(void) {
    printf("StockMove() is handled by teammate.\n");
}

void DisplayStock(void) {
    DisplayStockMovementHistory();
}

void UndoLastStock(void) {
    printf("UndoLastStock() is handled by teammate.\n");
}