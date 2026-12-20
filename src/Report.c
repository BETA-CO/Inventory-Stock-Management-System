/*
Functions Required
1. LowStock(); - Should display products having lower stock than the reorder level tabular format
2. ViewQuantity(); - Should display the quantity of all the products tabular format
3. TotalInventoryValue(); - Should display total price(sum of the qunatity of that products value)
of that product in tabular form and in this Total Iventory should also be shown non tabular format
(sum of total values of all the products)

Use Linked List and MergeSort in this Code nothing more than this
Everything has to be fetched locally from database and exiting the menu should free the memory but not affect the database

- Apeksha: Make the SQL code (if needed) and LowStock Function
- Ishika: Make the ViewQuantity and Total Inventory Value

Add Comments in all the functions stating the use of the lessons

1. Low Stock Report
2. View Quantity Report
3. Total Inventory Value
4. Exit to Main Menu

this has to be the menu

Import Note: Do not remove this comment!!!

*/

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <mysql.h>

/* MySQL connection and helper functions are declared in other files */
extern MYSQL *conn;
extern void readLine(char str[], int size);
extern void trim(char str[]);

/* ================================================================
   DATA STRUCTURES USED IN THE REPORT MODULE (only these two)

   1. Linked List : holds a local copy of every product. It is filled
                    from the database when the Report Menu opens and
                    freed when the menu closes.
   2. Merge Sort  : sorts that linked list. Each report sorts it in the
                    order that suits the report:
                      Low Stock Report      -> lowest Quantity first
                      View Quantity Report  -> ascending Product ID
                      Total Inventory Value -> highest total value first

   The database is only READ here. Nothing is ever changed in it.
   ================================================================ */

/* Structure for storing product details using Linked List */
struct ReportProduct
{
    int Product_id;
    char Name[51];
    double Price;
    int Quantity;
    int Reorder_level;

    struct ReportProduct *next;
};

/* Sort keys understood by the merge sort */
#define SORT_BY_ID 1
#define SORT_BY_QUANTITY 2
#define SORT_BY_VALUE 3

/* ================================================================
   LINKED LIST FUNCTIONS
   ================================================================ */

/*
 * createReportNode:
 *   LESSON USED: Linked List (creating a node).
 *   Allocates one node and fills it with one row from the database.
 *   NULL columns are replaced with 0 or an empty string so the program
 *   cannot crash. Returns the new node, or NULL if memory is full.
 */
static struct ReportProduct *createReportNode(MYSQL_ROW row)
{
    struct ReportProduct *newNode;

    newNode = (struct ReportProduct *)malloc(sizeof(struct ReportProduct));

    if (newNode == NULL)
    {
        printf("Memory allocation failed!\n");
        return NULL;
    }

    newNode->Product_id = row[0] ? atoi(row[0]) : 0;
    snprintf(newNode->Name, sizeof(newNode->Name), "%s", row[1] ? row[1] : "");
    newNode->Price = row[2] ? atof(row[2]) : 0.0;
    newNode->Quantity = row[3] ? atoi(row[3]) : 0;
    newNode->Reorder_level = row[4] ? atoi(row[4]) : 0;

    newNode->next = NULL;

    return newNode;
}

/*
 * freeReportList:
 *   LESSON USED: Linked List (traversal + deletion).
 *   Walks through the list node by node and frees every node. Called when
 *   the Report Menu closes, so no memory is leaked. The database is not
 *   touched.
 */
static void freeReportList(struct ReportProduct **head)
{
    struct ReportProduct *temp;

    while (*head != NULL)
    {
        temp = *head;
        *head = (*head)->next;

        free(temp);
    }
}

/*
 * loadReportProducts:
 *   LESSON USED: Linked List (insertion at the end).
 *   SQL: reads every product from the products table (SELECT only, so the
 *   database is not changed). Each row becomes one node that is added to
 *   the END of the list. A tail pointer is kept so each insert is quick.
 *   Returns 1 on success, 0 on failure.
 */
static int loadReportProducts(struct ReportProduct **head)
{
    MYSQL_RES *result;
    MYSQL_ROW row;

    struct ReportProduct *newNode;
    struct ReportProduct *tail = NULL;

    *head = NULL;

    if (mysql_query(conn,
        "SELECT Product_id, Name, Price, Quantity, Reorder_level "
        "FROM products ORDER BY Product_id") != 0)
    {
        printf("Database error: %s\n", mysql_error(conn));
        return 0;
    }

    result = mysql_store_result(conn);

    if (result == NULL)
    {
        printf("Could not fetch products!\n");
        return 0;
    }

    while ((row = mysql_fetch_row(result)) != NULL)
    {
        newNode = createReportNode(row);

        if (newNode == NULL)
        {
            mysql_free_result(result);
            freeReportList(head);
            return 0;
        }

        /* Insert node at the end of the Linked List */
        if (*head == NULL)
            *head = newNode;
        else
            tail->next = newNode;

        tail = newNode;
    }

    mysql_free_result(result);

    return 1;
}

/* ================================================================
   MERGE SORT FUNCTIONS
   ================================================================ */

/*
 * getMiddle:
 *   LESSON USED: Merge Sort (divide step) + Linked List traversal.
 *   Finds the middle node using two pointers. The slow pointer moves one
 *   node at a time and the fast pointer moves two, so when fast reaches
 *   the end, slow is in the middle.
 */
static struct ReportProduct *getMiddle(struct ReportProduct *head)
{
    struct ReportProduct *slow = head;
    struct ReportProduct *fast = head->next;

    while (fast != NULL && fast->next != NULL)
    {
        slow = slow->next;
        fast = fast->next->next;
    }

    return slow;
}

/*
 * comesFirst:
 *   LESSON USED: Merge Sort (comparison step).
 *   Decides whether node a should come before node b for the chosen sort
 *   key. Uses <= and >= so equal items keep their order (stable sort).
 */
static int comesFirst(struct ReportProduct *a, struct ReportProduct *b, int sortKey)
{
    if (sortKey == SORT_BY_QUANTITY)
        return a->Quantity <= b->Quantity;                           /* lowest quantity first */

    if (sortKey == SORT_BY_VALUE)
        return (a->Price * a->Quantity) >= (b->Price * b->Quantity); /* highest value first */

    return a->Product_id <= b->Product_id;                           /* ascending Product ID */
}

/*
 * mergeLists:
 *   LESSON USED: Merge Sort (merge step).
 *   Joins two already sorted linked lists into one sorted list by always
 *   taking the front node that should come first. Returns the new head.
 */
static struct ReportProduct *mergeLists(
    struct ReportProduct *first,
    struct ReportProduct *second,
    int sortKey)
{
    struct ReportProduct dummy;
    struct ReportProduct *tail = &dummy;

    dummy.next = NULL;

    while (first != NULL && second != NULL)
    {
        if (comesFirst(first, second, sortKey))
        {
            tail->next = first;
            first = first->next;
        }
        else
        {
            tail->next = second;
            second = second->next;
        }

        tail = tail->next;
    }

    tail->next = (first != NULL) ? first : second;

    return dummy.next;
}

/*
 * mergeSort:
 *   LESSON USED: Merge Sort (divide and conquer).
 *   Splits the list into two halves, sorts each half recursively, then
 *   merges the two sorted halves. Returns the new head of the sorted
 *   list. Time complexity: O(n log n).
 */
static struct ReportProduct *mergeSort(struct ReportProduct *head, int sortKey)
{
    struct ReportProduct *middle;
    struct ReportProduct *secondHalf;

    if (head == NULL || head->next == NULL)
    {
        return head;
    }

    /* Divide the list into two halves */
    middle = getMiddle(head);

    secondHalf = middle->next;
    middle->next = NULL;

    /* Sort both halves */
    head = mergeSort(head, sortKey);
    secondHalf = mergeSort(secondHalf, sortKey);

    /* Merge both sorted halves */
    return mergeLists(head, secondHalf, sortKey);
}

/* ================================================================
   REPORT 1 : LOW STOCK                (Apeksha)
   ================================================================ */

/*
 * LowStock:
 *   LESSON USED: Merge Sort + Linked List traversal.
 *   Sorts the list by Quantity (lowest first) using merge sort, then walks
 *   through it and prints, in a table, every product whose Quantity is
 *   lower than its Reorder Level.
 */
static void LowStock(struct ReportProduct **head)
{
    struct ReportProduct *temp;
    int found = 0;

    printf("\n========== LOW STOCK REPORT ==========\n");

    if (*head == NULL)
    {
        printf("No products found!\n");
        return;
    }

    *head = mergeSort(*head, SORT_BY_QUANTITY);
    temp = *head;

    printf("%-12s %-20s %-12s %-15s\n",
           "Product ID", "Name", "Quantity", "Reorder Level");

    while (temp != NULL)
    {
        if (temp->Quantity < temp->Reorder_level)
        {
            printf("%-12d %-20.20s %-12d %-15d\n",
                   temp->Product_id,
                   temp->Name,
                   temp->Quantity,
                   temp->Reorder_level);

            found = 1;
        }

        temp = temp->next;
    }

    if (found == 0)
    {
        printf("No low stock products found!\n");
    }
}

/* ================================================================
   REPORT 2 : VIEW QUANTITY            (Ishika)
   ================================================================ */

/*
 * ViewQuantity:
 *   LESSON USED: Merge Sort + Linked List traversal.
 *   Sorts the list by Product ID using merge sort (so the order is the
 *   same every time), then walks through it and prints the quantity of
 *   every product in a table.
 */
static void ViewQuantity(struct ReportProduct **head)
{
    struct ReportProduct *temp;

    printf("\n========== PRODUCT QUANTITY REPORT ==========\n");

    if (*head == NULL)
    {
        printf("No products found!\n");
        return;
    }

    *head = mergeSort(*head, SORT_BY_ID);
    temp = *head;

    printf("%-12s %-25s %-12s\n",
           "Product ID", "Name", "Quantity");

    while (temp != NULL)
    {
        printf("%-12d %-25.25s %-12d\n",
               temp->Product_id,
               temp->Name,
               temp->Quantity);

        temp = temp->next;
    }
}

/* ================================================================
   REPORT 3 : TOTAL INVENTORY VALUE    (Ishika)
   ================================================================ */

/*
 * TotalInventoryValue:
 *   LESSON USED: Merge Sort + Linked List traversal.
 *   Sorts the list by total value (Price x Quantity, highest first) using
 *   merge sort. Walks through the list once to print each product's value
 *   in a table, adding the values up as it goes. After the table it prints
 *   the sum of all values as a plain line (not in a table).
 */
static void TotalInventoryValue(struct ReportProduct **head)
{
    struct ReportProduct *temp;

    double productValue;
    double grandTotal = 0;

    printf("\n========== TOTAL INVENTORY VALUE ==========\n");

    if (*head == NULL)
    {
        printf("No products found!\n");
        return;
    }

    *head = mergeSort(*head, SORT_BY_VALUE);
    temp = *head;

    printf("%-12s %-20s %-12s %-12s %-15s\n",
           "Product ID", "Name", "Price", "Quantity", "Total Value");

    while (temp != NULL)
    {
        productValue = temp->Price * temp->Quantity;

        printf("%-12d %-20.20s %-12.2f %-12d %-15.2f\n",
               temp->Product_id,
               temp->Name,
               temp->Price,
               temp->Quantity,
               productValue);

        grandTotal = grandTotal + productValue;

        temp = temp->next;
    }

    printf("\nGrand Total Inventory Value: Rs. %.2f\n", grandTotal);
}

/* ================================================================
   MENU
   ================================================================ */

/*
 * ReportMenu:
 *   LESSON USED: Linked List (create, use, free).
 *   Entry point of the Report module. Fetches all products from the
 *   database into a local linked list once when the menu opens, shows the
 *   menu in a loop, and frees the whole list when the user exits. The
 *   database is never modified.
 */
void ReportMenu()
{
    int choice = -1;
    char buffer[50];
    char *end;

    struct ReportProduct *head = NULL;

    if (conn == NULL)
    {
        printf("Database is not connected!\n");
        return;
    }

    /* Fetch products from database */
    if (loadReportProducts(&head) == 0)
    {
        freeReportList(&head);
        return;
    }

    do
    {
        printf("\n========== REPORT MENU ==========\n");
        printf("1. Low Stock Report\n");
        printf("2. View Quantity Report\n");
        printf("3. Total Inventory Value\n");
        printf("0. Exit to Main Menu\n");

        printf("Enter your choice: ");

        readLine(buffer, sizeof(buffer));
        trim(buffer);

        choice = -1;

        if (buffer[0] != '\0')
        {
            long n = strtol(buffer, &end, 10);

            if (*end == '\0')
                choice = (int)n;
        }

        switch (choice)
        {
            case 1:
                LowStock(&head);
                break;

            case 2:
                ViewQuantity(&head);
                break;

            case 3:
                TotalInventoryValue(&head);
                break;

            case 0:
                printf("Returning to Main Menu...\n");
                break;

            default:
                printf("Invalid choice!\n");
        }

    } while (choice != 0);

    /* Free memory when exiting Report Menu (database is NOT touched) */
    freeReportList(&head);
}