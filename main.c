// Built in Libraries
#include <stdio.h>
#include <stdlib.h>
#include <mysql.h>
// Userdefined Libraries
#include "src/MainManagement.c"
#include "src/Product.c"
#include "src/Report.c"
#include "src/Stock.c"
#include "src/Supplier.c"

int main()
{
    int choice;
    char message[150];

    if (logincheck() == 0)
    {
        do
        {
            printf("1. Product Menu\n2. Supplier Menu\n3. Stock Menu\n4. Reports\n0. Exit\n");
            printf("Enter your choice: ");
            scanf("%d", &choice);

            clearInput();

            system("cls");

            switch (choice)
            {
            case 1:
                // ProductMenu(); //Dev Uncomment for testing
                break;
            case 2:
                SupplierMenu();
                break;
            case 3:
                // StockMenu(); //Kimaya
                break;
            case 4:
                // Reports(); //Ishika and Apeksha
                break;
            case 0:
                mysql_close(conn);
                printf("Exiting The System, Goodbye!\n");
                sprintf(message, "User '%s' logged out!", currentUser);
                writeLog(message);
                break;
            default:
                printf("Invalid choice\n");
            }
        } while (choice != 0);
    }
    return 0;
}