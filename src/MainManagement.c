#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <mysql.h>

MYSQL *conn = NULL;
FILE *logFile = NULL;
char currentUser[51] = "";

// Clear remaining input from buffer
void clearInput()
{
    int c;

    while ((c = getchar()) != '\n' && c != EOF)
        ;
}

// Read string input safely
void readLine(char str[], int size)
{
    if (fgets(str, size, stdin) == NULL)
    {
        str[0] = '\0';
        return;
    }

    size_t len = strlen(str);

    if (len > 0 && str[len - 1] == '\n')
    {
        str[len - 1] = '\0';
    }
    else
    {
        clearInput();
    }
}

// Convert password into hexadecimal
void convertToHex(char password[], char hex[])
{
    int i, j = 0;

    for (i = 0; password[i] != '\0'; i++)
    {
        sprintf(&hex[j], "%02X",
                (unsigned char)password[i]);

        j += 2;
    }

    hex[j] = '\0';
}

// Write application logs
void writeLog(char message[])
{
    logFile = fopen("logs.txt", "a");

    if (logFile == NULL)
    {
        printf("Unable to open log file!\n");
        return;
    }

    time_t currentTime = time(NULL);
    struct tm *localTime = localtime(&currentTime);

    char timestamp[30];

    strftime(timestamp, sizeof(timestamp),
             "%Y-%m-%d %H:%M:%S", localTime);

    fprintf(logFile, "[%s] %s\n", timestamp, message);

    fclose(logFile);
}

void trim(char str[])
{
    int start = 0;
    int end = strlen(str) - 1;

    while (isspace((unsigned char)str[start]))
        start++;

    while (end >= start && isspace((unsigned char)str[end]))
        end--;

    str[end + 1] = '\0';

    if (start > 0)
        memmove(str, str + start, end - start + 2);
}

// Load environment variables from .env
int loadEnv()
{
    FILE *file = fopen("src/.env", "r");

    if (file == NULL)
    {
        printf("Unable to open .env file!\n");
        return 0;
    }

    char line[512];

    while (fgets(line, sizeof(line), file))
    {
        trim(line);

        // Skip empty lines and comments
        if (line[0] == '\0' || line[0] == '#')
            continue;

        char *separator = strchr(line, '=');

        if (separator == NULL)
            continue;

        *separator = '\0';

        char *key = line;
        char *value = separator + 1;

        trim(key);
        trim(value);

        if (key[0] == '\0')
            continue;

        if (_putenv_s(key, value) != 0)
        {
            fclose(file);
            return 0;
        }
    }

    fclose(file);

    return 1;
}

// Connect to MySQL database

int connectDB()
{
    if (!loadEnv())
    {
        printf("Environment Configuration Failed!\n");
        return 0;
    }

    const char *host = getenv("DB_HOST");
    const char *user = getenv("DB_USER");
    const char *password = getenv("DB_PASSWORD");
    const char *database = getenv("DB_NAME");
    const char *portString = getenv("DB_PORT");

    if (host == NULL || user == NULL ||
        password == NULL || database == NULL ||
        portString == NULL)
    {
        printf("Missing Database Environment Variables!\n");
        return 0;
    }

    char *end;
    unsigned long port = strtoul(portString, &end, 10);

    if (*portString == '\0' || *end != '\0' || port == 0 || port > 65535)
    {
        printf("Invalid Database Port!\n");
        return 0;
    }

    conn = mysql_init(NULL);

    if (conn == NULL)
    {
        printf("MySQL Initialization Failed!\n");
        return 0;
    }

    if (mysql_real_connect(
            conn,
            host,
            user,
            password,
            database,
            (unsigned int)port,
            NULL,
            0) == NULL)
    {
        printf("Connection Failed: %s\n", mysql_error(conn));

        mysql_close(conn);
        conn = NULL;

        return 0;
    }

    printf("Connected to Database Successfully!\n");

    writeLog("Database Connected Successfully!");

    return 1;
}

// Check total registered users
int checkDatabase()
{
    MYSQL_RES *result;
    MYSQL_ROW row;

    if (mysql_query(conn,
                    "SELECT COUNT(*) FROM MainManagement"))
    {
        printf("Database Error: %s\n",
               mysql_error(conn));

        return -1;
    }

    result = mysql_store_result(conn);

    if (result == NULL)
        return -1;

    row = mysql_fetch_row(result);

    if (row == NULL)
    {
        mysql_free_result(result);
        return -1;
    }

    int count = atoi(row[0]);

    mysql_free_result(result);

    return count;
}

// Check whether username exists
int userExists(char username[], char storedHex[])
{
    MYSQL_STMT *stmt;

    MYSQL_BIND param[1];
    MYSQL_BIND result[1];

    unsigned long usernameLength =
        (unsigned long)strlen(username);

    stmt = mysql_stmt_init(conn);

    if (stmt == NULL)
        return -1;

    const char *query =
        "SELECT password_hex FROM MainManagement WHERE username = ?";

    if (mysql_stmt_prepare(stmt, query, strlen(query)))
    {
        printf("Query Error: %s\n",
               mysql_stmt_error(stmt));

        mysql_stmt_close(stmt);
        return -1;
    }

    memset(param, 0, sizeof(param));

    param[0].buffer_type = MYSQL_TYPE_STRING;
    param[0].buffer = username;
    param[0].buffer_length = usernameLength;

    if (mysql_stmt_bind_param(stmt, param) ||
        mysql_stmt_execute(stmt))
    {
        printf("Execution Error: %s\n",
               mysql_stmt_error(stmt));

        mysql_stmt_close(stmt);
        return -1;
    }

    if (mysql_stmt_store_result(stmt))
    {
        mysql_stmt_close(stmt);
        return -1;
    }

    memset(result, 0, sizeof(result));
    memset(storedHex, 0, 101);

    result[0].buffer_type = MYSQL_TYPE_STRING;
    result[0].buffer = storedHex;
    result[0].buffer_length = 100;

    if (mysql_stmt_bind_result(stmt, result))
    {
        mysql_stmt_close(stmt);
        return -1;
    }

    int status = mysql_stmt_fetch(stmt);

    mysql_stmt_close(stmt);

    if (status == 0)
        return 1;

    if (status == MYSQL_NO_DATA)
        return 0;

    return -1;
}

// Register new user
int registerUser(char username[], char passwordHex[])
{
    MYSQL_STMT *stmt;
    MYSQL_BIND param[2];

    stmt = mysql_stmt_init(conn);

    if (stmt == NULL)
        return 0;

    const char *query =
        "INSERT INTO MainManagement (username, password_hex) VALUES (?, ?)";

    if (mysql_stmt_prepare(stmt, query, strlen(query)))
    {
        printf("Query Error: %s\n",
               mysql_stmt_error(stmt));

        mysql_stmt_close(stmt);
        return 0;
    }

    memset(param, 0, sizeof(param));

    param[0].buffer_type = MYSQL_TYPE_STRING;
    param[0].buffer = username;
    param[0].buffer_length = strlen(username);

    param[1].buffer_type = MYSQL_TYPE_STRING;
    param[1].buffer = passwordHex;
    param[1].buffer_length = strlen(passwordHex);

    if (mysql_stmt_bind_param(stmt, param))
    {
        mysql_stmt_close(stmt);
        return 0;
    }

    int success = mysql_stmt_execute(stmt) == 0;

    if (!success)
    {
        printf("Registration Error: %s\n",
               mysql_stmt_error(stmt));
    }

    mysql_stmt_close(stmt);

    return success;
}

// Registration system
int registration()
{
    char username[51];
    char password[50];
    char confirmPassword[50];

    char passwordHex[101];

    printf("\n================================\n");
    printf("         USER REGISTRATION      \n");
    printf("================================\n");

    printf("Enter Username: ");
    readLine(username, sizeof(username));

    if (strlen(username) == 0)
    {
        printf("\nUsername cannot be empty!\n");
        return 0;
    }

    printf("Enter Password: ");
    readLine(password, sizeof(password));

    if (strlen(password) == 0)
    {
        printf("\nPassword cannot be empty!\n");
        return 0;
    }

    printf("Confirm Password: ");
    readLine(confirmPassword, sizeof(confirmPassword));

    if (strcmp(password, confirmPassword) != 0)
    {
        printf("\nPasswords do not match!\n");
        return 0;
    }

    convertToHex(password, passwordHex);

    if (registerUser(username, passwordHex))
    {
        printf("\nRegistration Successful!\n");

        strcpy(currentUser, username);
        writeLog("New User Registered Successfully!");

        return 1;
    }
    else
    {
        printf("\nRegistration Failed!\n");

        return 0;
    }
}

// Login system
int login()
{
    char username[51];
    char password[50];

    char storedHex[101] = {0};
    char loginHex[101] = {0};

    printf("\n================================\n");
    printf("             LOGIN              \n");
    printf("================================\n");

    printf("Enter Username: ");
    readLine(username, sizeof(username));

    if (strlen(username) == 0)
    {
        printf("\nUsername cannot be empty!\n");
        return 0;
    }

    int exists = userExists(username, storedHex);

    if (exists == -1)
    {
        printf("\nDatabase Error!\n");
        return 0;
    }

    if (exists == 0)
    {
        printf("\nUsername Not Found!\n");
        return 0;
    }

    printf("Enter Password: ");
    readLine(password, sizeof(password));

    if (strlen(password) == 0)
    {
        printf("\nPassword cannot be empty!\n");
        return 0;
    }

    convertToHex(password, loginHex);

    if (strcmp(storedHex, loginHex) == 0)
    {
        printf("\nLogin Successful!\n");
        printf("Welcome, %s!\n", username);

        strcpy(currentUser, username);

        char message[150];

        sprintf(message, "User '%s' logged in successfully!", username);

        writeLog(message);

        return 1;
    }
    else
    {
        printf("\nIncorrect Password!\n");

        writeLog("Failed Login Attempt!");

        return 0;
    }
}

// Main authentication controller
int logincheck()
{
    int count;
    int authenticated = 0;

    if (!connectDB())
        return 1;

    printf("\n================================\n");
    printf("       USER AUTHENTICATION      \n");
    printf("================================\n");

    count = checkDatabase();

    if (count == -1)
    {
        printf("Unable to check database!\n");
    }

    else if (count == 0)
    {
        printf("\nNo Users Found in Database!");
        printf("\nRegistration Available.\n");

        authenticated = registration();
    }

    else
    {
        authenticated = login();
    }

    if (!authenticated)
    {
        mysql_close(conn);
        conn = NULL;
    }

    return authenticated ? 0 : 1;
}