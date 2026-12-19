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
extern void readLine(char str[], int size);
extern void writeLog(char message[]);
extern void trim(char str[]);


struct StockMovement
{
    int Movement_id;
    int Product_id;
    char Movement_type[10]; /* "IN", "OUT", "MOVE" */
    int Quantity;
    char From_loc[MAX_LOC];
    char To_loc[MAX_LOC];
    struct StockMovement *next;
};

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

static void askStockPositiveInt(const char *prompt, int *value)
{
    while (!readStockInt(prompt, value) || *value <= 0)
        printf("Invalid input! Enter a whole number greater than 0.\n");
}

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

static int getProductQuantityInDB(int productId, int *outQty)
{
    MYSQL_STMT *stmt = mysql_stmt_init(conn);
    if (stmt == NULL)
        return 0;

    const char *query = "SELECT Quantity FROM products WHERE Product_id = ?";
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

    int qty = 0;
    MYSQL_BIND res[1];
    memset(res, 0, sizeof(res));
    res[0].buffer_type = MYSQL_TYPE_LONG;
    res[0].buffer = (char *)&qty;

    if (mysql_stmt_bind_result(stmt, res) || mysql_stmt_fetch(stmt) == MYSQL_NO_DATA)
    {
        mysql_stmt_close(stmt);
        return 0;
    }

    mysql_stmt_close(stmt);
    *outQty = qty;
    return 1;
}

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
    snprintf(logMsg, sizeof(logMsg),
             "User '%s' %s ID %d (Product %d, Qty %d, %s -> %s).",
             currentUser, type, newMovId, productId, qty, fromLoc, toLoc);
    writeLog(logMsg);

    printf("\n%s Recorded Successfully! (Movement ID: %d)\n", type, newMovId);
    return 1;
}

void StockIn(struct StockMovement **top)
{
    int productId = 0, qty = 0, currentQty = 0;
    char fromLoc[MAX_LOC], toLoc[MAX_LOC];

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
    askStockText("From Location (max 99): ", fromLoc, MAX_LOC - 1);
    askStockText("To Location (max 99): ", toLoc, MAX_LOC - 1);

    if (equalsIgnoreCase(fromLoc, toLoc))
    {
        printf("From Location and To Location cannot be the same!\n");
        return;
    }

    recordAndAdjustStock(top, productId, "IN", qty, qty, fromLoc, toLoc);
}

void StockOut(struct StockMovement **top)
{
    int productId = 0, qty = 0, currentQty = 0;
    char fromLoc[MAX_LOC], toLoc[MAX_LOC];

    printf("\n================================\n");
    printf("         STOCK OUT (ISSUE)      \n");
    printf("================================\n");

    askStockPositiveInt("Enter Product ID: ", &productId);
    if (!getProductQuantityInDB(productId, &currentQty))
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

    askStockText("From Location (max 99): ", fromLoc, MAX_LOC - 1);
    askStockText("To Location / Customer (max 99): ", toLoc, MAX_LOC - 1);

    if (equalsIgnoreCase(fromLoc, toLoc))
    {
        printf("From Location and To Location cannot be the same!\n");
        return;
    }

    recordAndAdjustStock(top, productId, "OUT", qty, -qty, fromLoc, toLoc);
}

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