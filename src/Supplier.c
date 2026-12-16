#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <mysql.h>

extern MYSQL *conn;
extern char currentUser[51];
extern void clearInput();
extern void readLine(char str[], int size);
extern void writeLog(char message[]);
extern void trim(char str[]);

struct Supplier
{
    int Supplier_id;
    char Name[51];
    char Contact[11];
    char Email[51];
    char Address[251];
    struct Supplier *next;
};

static struct Supplier *findSupplierById(struct Supplier *head, int id)
{
    struct Supplier *curr = head;
    while (curr != NULL)
    {
        if (curr->Supplier_id == id)
            return curr;
        curr = curr->next;
    }
    return NULL;
}

static void insertSupplierSorted(struct Supplier **head, struct Supplier *newNode)
{
    if (*head == NULL || newNode->Supplier_id < (*head)->Supplier_id)
    {
        newNode->next = *head;
        *head = newNode;
        return;
    }

    struct Supplier *curr = *head;
    while (curr->next != NULL && curr->next->Supplier_id < newNode->Supplier_id)
    {
        curr = curr->next;
    }

    newNode->next = curr->next;
    curr->next = newNode;
}

static void freeSupplierList(struct Supplier **head)
{
    struct Supplier *curr = *head;
    while (curr != NULL)
    {
        struct Supplier *next = curr->next;
        free(curr);
        curr = next;
    }
    *head = NULL;
}

static int loadSuppliersFromDB(struct Supplier **head)
{
    MYSQL_RES *result;
    MYSQL_ROW row;
    struct Supplier *tail = NULL;

    freeSupplierList(head);

    if (mysql_query(conn,
                    "SELECT Supplier_id, Name, Contact, Email, Address "
                    "FROM suppliers ORDER BY Supplier_id ASC"))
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
        struct Supplier *node = (struct Supplier *)malloc(sizeof(struct Supplier));
        if (node == NULL)
        {
            printf("Memory Allocation Failed!\n");
            mysql_free_result(result);
            freeSupplierList(head);
            return 0;
        }

        node->Supplier_id = row[0] ? atoi(row[0]) : 0;
        snprintf(node->Name, sizeof(node->Name), "%s", row[1] ? row[1] : "");
        snprintf(node->Contact, sizeof(node->Contact), "%s", row[2] ? row[2] : "");
        snprintf(node->Email, sizeof(node->Email), "%s", row[3] ? row[3] : "");
        snprintf(node->Address, sizeof(node->Address), "%s", row[4] ? row[4] : "");
        node->next = NULL;

        if (*head == NULL)
        {
            *head = node;
            tail = node;
        }
        else
        {
            tail->next = node;
            tail = node;
        }
    }

    mysql_free_result(result);
    return 1;
}

static int readSupplierInt(const char *prompt, int *value)
{
    printf("%s", prompt);
    if (scanf("%d", value) != 1)
    {
        clearInput();
        return 0;
    }
    clearInput();
    return 1;
}

static int readSupplierField(const char *prompt, char *dest, size_t maxLen, int allowEmpty)
{
    char buffer[300];

    while (1)
    {
        printf("%s", prompt);
        readLine(buffer, sizeof(buffer));
        trim(buffer);

        size_t len = strlen(buffer);

        if (len == 0)
        {
            if (allowEmpty)
                return 0;

            printf("This field cannot be empty!\n");
            continue;
        }

        if (len > maxLen)
        {
            printf("Input too long! Maximum %lu characters allowed.\n",
                   (unsigned long)maxLen);
            continue;
        }

        strcpy(dest, buffer);
        return 1;
    }
}

static void printSupplierDetails(const struct Supplier *s)
{
    printf("\n--------------------------------\n");
    printf("Supplier ID : %d\n", s->Supplier_id);
    printf("Name        : %s\n", s->Name);
    printf("Contact     : %s\n", s->Contact);
    printf("Email       : %s\n", s->Email);
    printf("Address     : %s\n", s->Address);
    printf("--------------------------------\n");
}

void AddSupplier(struct Supplier **head)
{
    int id;
    MYSQL_STMT *stmt;
    MYSQL_BIND param[5];

    printf("\n================================\n");
    printf("        ADD NEW SUPPLIER        \n");
    printf("================================\n");

    if (!readSupplierInt("Enter Supplier ID: ", &id) || id <= 0)
    {
        printf("Invalid Supplier ID! Please enter a positive integer.\n");
        return;
    }

    if (findSupplierById(*head, id) != NULL)
    {
        printf("Supplier with ID %d already exists!\n", id);
        return;
    }

    struct Supplier *newNode = (struct Supplier *)malloc(sizeof(struct Supplier));
    if (newNode == NULL)
    {
        printf("Memory Allocation Failed!\n");
        return;
    }

    newNode->Supplier_id = id;
    newNode->next = NULL;

    readSupplierField("Enter Supplier Name (max 50): ", newNode->Name, 50, 0);
    readSupplierField("Enter Contact (max 10): ", newNode->Contact, 10, 0);
    readSupplierField("Enter Email (max 50): ", newNode->Email, 50, 0);
    readSupplierField("Enter Address (max 250): ", newNode->Address, 250, 0);

    stmt = mysql_stmt_init(conn);
    if (stmt == NULL)
    {
        printf("Database Statement Initialization Failed!\n");
        free(newNode);
        return;
    }

    const char *query =
        "INSERT INTO suppliers (Supplier_id, Name, Contact, Email, Address) "
        "VALUES (?, ?, ?, ?, ?)";

    if (mysql_stmt_prepare(stmt, query, (unsigned long)strlen(query)))
    {
        printf("Query Error: %s\n", mysql_stmt_error(stmt));
        mysql_stmt_close(stmt);
        free(newNode);
        return;
    }

    memset(param, 0, sizeof(param));

    param[0].buffer_type = MYSQL_TYPE_LONG;
    param[0].buffer = (char *)&newNode->Supplier_id;

    param[1].buffer_type = MYSQL_TYPE_STRING;
    param[1].buffer = newNode->Name;
    param[1].buffer_length = (unsigned long)strlen(newNode->Name);

    param[2].buffer_type = MYSQL_TYPE_STRING;
    param[2].buffer = newNode->Contact;
    param[2].buffer_length = (unsigned long)strlen(newNode->Contact);

    param[3].buffer_type = MYSQL_TYPE_STRING;
    param[3].buffer = newNode->Email;
    param[3].buffer_length = (unsigned long)strlen(newNode->Email);

    param[4].buffer_type = MYSQL_TYPE_STRING;
    param[4].buffer = newNode->Address;
    param[4].buffer_length = (unsigned long)strlen(newNode->Address);

    if (mysql_stmt_bind_param(stmt, param) || mysql_stmt_execute(stmt))
    {
        printf("Insert Error: %s\n", mysql_stmt_error(stmt));
        mysql_stmt_close(stmt);
        free(newNode);
        return;
    }

    mysql_stmt_close(stmt);
    insertSupplierSorted(head, newNode);

    char logMsg[150];
    snprintf(logMsg, sizeof(logMsg),
             "User '%s' added supplier ID %d (%s).",
             currentUser, newNode->Supplier_id, newNode->Name);
    writeLog(logMsg);

    printf("\nSupplier Added Successfully!\n");
}

void DisplaySupplier(struct Supplier *head)
{
    printf("\n========================================================================================\n");
    printf("                                    ALL SUPPLIERS                                       \n");
    printf("========================================================================================\n");

    if (head == NULL)
    {
        printf("No suppliers found.\n");
        return;
    }

    printf("%-6s | %-20s | %-12s | %-24s | %-25s\n",
           "ID", "Name", "Contact", "Email", "Address");
    printf("----------------------------------------------------------------------------------------\n");

    int count = 0;
    struct Supplier *curr = head;
    while (curr != NULL)
    {
        printf("%-6d | %-20.20s | %-12.10s | %-24.24s | %-25.25s\n",
               curr->Supplier_id,
               curr->Name,
               curr->Contact,
               curr->Email,
               curr->Address);
        count++;
        curr = curr->next;
    }

    printf("----------------------------------------------------------------------------------------\n");
    printf("Total Suppliers: %d\n", count);
}

void SearchSupplier(struct Supplier *head)
{
    int id;

    printf("\n================================\n");
    printf("       SEARCH SUPPLIER BY ID    \n");
    printf("================================\n");

    if (head == NULL)
    {
        printf("No suppliers available.\n");
        return;
    }

    if (!readSupplierInt("Enter Supplier ID to search: ", &id))
    {
        printf("Invalid Supplier ID!\n");
        return;
    }

    struct Supplier *found = findSupplierById(head, id);
    if (found == NULL)
    {
        printf("Supplier with ID %d not found!\n", id);
        return;
    }

    printSupplierDetails(found);
}

void DeleteSupplier(struct Supplier **head)
{
    int id;
    MYSQL_STMT *stmt;
    MYSQL_BIND param[1];

    printf("\n================================\n");
    printf("       DELETE SUPPLIER BY ID    \n");
    printf("================================\n");

    if (*head == NULL)
    {
        printf("No suppliers available to delete.\n");
        return;
    }

    if (!readSupplierInt("Enter Supplier ID to delete: ", &id))
    {
        printf("Invalid Supplier ID!\n");
        return;
    }

    struct Supplier *curr = *head;
    struct Supplier *prev = NULL;

    while (curr != NULL && curr->Supplier_id != id)
    {
        prev = curr;
        curr = curr->next;
    }

    if (curr == NULL)
    {
        printf("Supplier with ID %d not found!\n", id);
        return;
    }

    stmt = mysql_stmt_init(conn);
    if (stmt == NULL)
    {
        printf("Database Statement Initialization Failed!\n");
        return;
    }

    const char *query = "DELETE FROM suppliers WHERE Supplier_id = ?";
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

    my_ulonglong affected = mysql_stmt_affected_rows(stmt);
    mysql_stmt_close(stmt);

    if (affected == 0)
    {
        printf("Supplier with ID %d was not found in database.\n", id);
        return;
    }

    if (prev == NULL)
        *head = curr->next;
    else
        prev->next = curr->next;

    char logMsg[150];
    snprintf(logMsg, sizeof(logMsg),
             "User '%s' deleted supplier ID %d (%s).",
             currentUser, curr->Supplier_id, curr->Name);
    writeLog(logMsg);

    free(curr);
    printf("\nSupplier Deleted Successfully!\n");
}

void UpdateSupplier(struct Supplier *head)
{
    int id;
    MYSQL_STMT *stmt;
    MYSQL_BIND param[5];

    printf("\n================================\n");
    printf("       UPDATE SUPPLIER BY ID    \n");
    printf("================================\n");

    if (head == NULL)
    {
        printf("No suppliers available to update.\n");
        return;
    }

    if (!readSupplierInt("Enter Supplier ID to update: ", &id))
    {
        printf("Invalid Supplier ID!\n");
        return;
    }

    struct Supplier *s = findSupplierById(head, id);
    if (s == NULL)
    {
        printf("Supplier with ID %d not found!\n", id);
        return;
    }

    printSupplierDetails(s);
    printf("Enter new details (leave blank to keep current value):\n");

    char newName[51];
    char newContact[11];
    char newEmail[51];
    char newAddress[251];

    strcpy(newName, s->Name);
    strcpy(newContact, s->Contact);
    strcpy(newEmail, s->Email);
    strcpy(newAddress, s->Address);

    readSupplierField("New Name (max 50): ", newName, 50, 1);
    readSupplierField("New Contact (max 10): ", newContact, 10, 1);
    readSupplierField("New Email (max 50): ", newEmail, 50, 1);
    readSupplierField("New Address (max 250): ", newAddress, 250, 1);

    stmt = mysql_stmt_init(conn);
    if (stmt == NULL)
    {
        printf("Database Statement Initialization Failed!\n");
        return;
    }

    const char *query =
        "UPDATE suppliers SET Name = ?, Contact = ?, Email = ?, Address = ? "
        "WHERE Supplier_id = ?";

    if (mysql_stmt_prepare(stmt, query, (unsigned long)strlen(query)))
    {
        printf("Query Error: %s\n", mysql_stmt_error(stmt));
        mysql_stmt_close(stmt);
        return;
    }

    memset(param, 0, sizeof(param));

    param[0].buffer_type = MYSQL_TYPE_STRING;
    param[0].buffer = newName;
    param[0].buffer_length = (unsigned long)strlen(newName);

    param[1].buffer_type = MYSQL_TYPE_STRING;
    param[1].buffer = newContact;
    param[1].buffer_length = (unsigned long)strlen(newContact);

    param[2].buffer_type = MYSQL_TYPE_STRING;
    param[2].buffer = newEmail;
    param[2].buffer_length = (unsigned long)strlen(newEmail);

    param[3].buffer_type = MYSQL_TYPE_STRING;
    param[3].buffer = newAddress;
    param[3].buffer_length = (unsigned long)strlen(newAddress);

    param[4].buffer_type = MYSQL_TYPE_LONG;
    param[4].buffer = (char *)&id;

    if (mysql_stmt_bind_param(stmt, param) || mysql_stmt_execute(stmt))
    {
        printf("Update Error: %s\n", mysql_stmt_error(stmt));
        mysql_stmt_close(stmt);
        return;
    }

    mysql_stmt_close(stmt);

    strcpy(s->Name, newName);
    strcpy(s->Contact, newContact);
    strcpy(s->Email, newEmail);
    strcpy(s->Address, newAddress);

    char logMsg[150];
    snprintf(logMsg, sizeof(logMsg),
             "User '%s' updated supplier ID %d (%s).",
             currentUser, s->Supplier_id, s->Name);
    writeLog(logMsg);

    printf("\nSupplier Updated Successfully!\n");
}

void SupplierMenu()
{
    int choice = -1;
    struct Supplier *head = NULL;

    if (conn == NULL)
    {
        printf("Database is not connected!\n");
        return;
    }

    if (!loadSuppliersFromDB(&head))
    {
        printf("Unable to load suppliers from database!\n");
        return;
    }

    do
    {
        printf("\n================================\n");
        printf("       SUPPLIER MANAGEMENT      \n");
        printf("================================\n");

        printf("1. Add New Supplier\n");
        printf("2. Display All Suppliers\n");
        printf("3. Search Supplier By ID\n");
        printf("4. Delete Supplier By ID\n");
        printf("5. Update Supplier By ID\n");
        printf("0. Back to Main Menu\n");

        printf("================================\n");
        printf("Enter Your Choice: ");

        if (scanf("%d", &choice) != 1)
        {
            printf("Invalid Input!\n");
            clearInput();
            choice = -1;
            continue;
        }

        clearInput();

        system("cls");

        switch (choice)
        {
        case 1:
            AddSupplier(&head);
            break;

        case 2:
            DisplaySupplier(head);
            break;

        case 3:
            SearchSupplier(head);
            break;

        case 4:
            DeleteSupplier(&head);
            break;

        case 5:
            UpdateSupplier(head);
            break;

        case 0:
            printf("\nReturning to Main Menu...\n");
            break;

        default:
            printf("\nInvalid Choice\n");
            break;
        }
    } while (choice != 0);

    freeSupplierList(&head);
}