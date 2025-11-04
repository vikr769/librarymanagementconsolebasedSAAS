// library_abpslib_full.cpp
// Compile: g++ -std=c++11 library_abpslib_full.cpp -o library -lmysql

#include <iostream>
#include <mysql.h>
#include <sstream>
#include <string>
#include <iomanip>
#include <limits>
#include <windows.h>
#define nullptr 0

using namespace std;

// ---------------- DB Info ----------------
const char* HOST = "localhost";
const char* USER = "root";
const char* PW = "Vikram@1512";
const unsigned int PORT = 3306;
const char* DBNAME = "vdb";

// ---------------- Helper Functions ----------------
string toStr(int n) { stringstream ss; ss << n; return ss.str(); }
string toStr(double n) { stringstream ss; ss << fixed << setprecision(2) << n; return ss.str(); }

string escapeString(MYSQL* conn, const string& s) {
    if (!conn) return s;
    size_t maxLen = s.length() * 2 + 1;
    char* buf = new char[maxLen];
    unsigned long len = mysql_real_escape_string(conn, buf, s.c_str(), (unsigned long)s.length());
    string ret(buf, len);
    delete[] buf;
    return ret;
}

void pauseAndClear(int ms = 1200) { Sleep(ms); system("cls"); }

// ---------------- Forward Declarations ----------------
bool ensureTables(MYSQL* conn);
MYSQL_RES* runSelect(MYSQL* conn, const string& q);
bool studentExists(MYSQL* conn, const string& sid);
bool bookExists(MYSQL* conn, int bookID);
int getQuantityForBook(MYSQL* conn, int bookID);
double getPriceForBook(MYSQL* conn, int bookID);

bool adminLogin(MYSQL* conn);
void addBook(MYSQL* conn);
void deleteBook(MYSQL* conn);
void listBooks(MYSQL* conn);

void addStudent(MYSQL* conn);
void deleteStudent(MYSQL* conn);
void listStudents(MYSQL* conn);

void borrowGeneric(MYSQL* conn, const string& sid);
void returnGeneric(MYSQL* conn, const string& sid);
void listBorrowRecords(MYSQL* conn);
void studentMenu(MYSQL* conn, const string& sid);
void adminMenu(MYSQL* conn);

// ---------------- DB + Table Setup ----------------
bool ensureTables(MYSQL* conn) {
    string createDB = string("CREATE DATABASE IF NOT EXISTS ") + DBNAME + ";";
    if (mysql_query(conn, createDB.c_str())) { cerr << "Error creating database: " << mysql_error(conn) << endl; return false; }
    string useDB = string("USE ") + DBNAME + ";";
    if (mysql_query(conn, useDB.c_str())) { cerr << "Error selecting database: " << mysql_error(conn) << endl; return false; }

    string q1 =
        "CREATE TABLE IF NOT EXISTS lib ("
        " BookID INT AUTO_INCREMENT PRIMARY KEY,"
        " Name VARCHAR(150) NOT NULL UNIQUE,"
        " Author VARCHAR(100),"
        " Category VARCHAR(100),"
        " Quantity INT NOT NULL DEFAULT 0,"
        " Price DECIMAL(10,2) NOT NULL DEFAULT 0.00,"
        " AddedDate TIMESTAMP DEFAULT CURRENT_TIMESTAMP"
        ") ENGINE=InnoDB DEFAULT CHARSET=utf8mb4;";

    string q2 =
        "CREATE TABLE IF NOT EXISTS student ("
        " StudentID VARCHAR(20) PRIMARY KEY,"
        " Name VARCHAR(100) NOT NULL,"
        " Email VARCHAR(100) UNIQUE,"
        " Phone VARCHAR(15),"
        " RegDate TIMESTAMP DEFAULT CURRENT_TIMESTAMP"
        ") ENGINE=InnoDB DEFAULT CHARSET=utf8mb4;";

    string q3 =
        "CREATE TABLE IF NOT EXISTS borrow ("
        " BorrowID INT AUTO_INCREMENT PRIMARY KEY,"
        " StudentID VARCHAR(20),"
        " BookID INT,"
        " BorrowDate DATETIME DEFAULT CURRENT_TIMESTAMP,"
        " DueDate DATETIME,"
        " ReturnDate DATETIME,"
        " Fine DECIMAL(10,2) DEFAULT 0.00,"
        " Status ENUM('Borrowed','Returned','Overdue') DEFAULT 'Borrowed',"
        " FOREIGN KEY (StudentID) REFERENCES student(StudentID) ON DELETE CASCADE,"
        " FOREIGN KEY (BookID) REFERENCES lib(BookID) ON DELETE CASCADE"
        ") ENGINE=InnoDB DEFAULT CHARSET=utf8mb4;";

    string q4 =
        "CREATE TABLE IF NOT EXISTS admin ("
        " AdminID INT AUTO_INCREMENT PRIMARY KEY,"
        " Username VARCHAR(50) UNIQUE,"
        " Password VARCHAR(255) NOT NULL,"
        " CreatedOn TIMESTAMP DEFAULT CURRENT_TIMESTAMP"
        ") ENGINE=InnoDB DEFAULT CHARSET=utf8mb4;";

    if (mysql_query(conn, q1.c_str())) { cerr << "Error creating lib: " << mysql_error(conn) << endl; return false; }
    if (mysql_query(conn, q2.c_str())) { cerr << "Error creating student: " << mysql_error(conn) << endl; return false; }
    if (mysql_query(conn, q3.c_str())) { cerr << "Error creating borrow: " << mysql_error(conn) << endl; return false; }
    if (mysql_query(conn, q4.c_str())) { cerr << "Error creating admin: " << mysql_error(conn) << endl; return false; }

    // Insert default admin if none exists
    MYSQL_RES* res = runSelect(conn, "SELECT COUNT(*) FROM admin;");
    if (res) {
        MYSQL_ROW row = mysql_fetch_row(res);
        if (row && row[0] && atoll(row[0]) == 0) {
            mysql_query(conn, "INSERT INTO admin (Username, Password) VALUES ('admin', 'admin123');");
        }
        mysql_free_result(res);
    }

    return true;
}

// ---------------- SQL SELECT Helper ----------------
MYSQL_RES* runSelect(MYSQL* conn, const string& q) {
    if (mysql_query(conn, q.c_str())) { cerr << "Query error: " << mysql_error(conn) << endl; return nullptr; }
    return mysql_store_result(conn);
}

// ---------------- Student / Book Checks ----------------
bool studentExists(MYSQL* conn, const string& sid) {
    string q = "SELECT 1 FROM student WHERE StudentID='" + escapeString(conn, sid) + "' LIMIT 1;";
    MYSQL_RES* res = runSelect(conn, q);
    if (!res) return false;
    bool exists = mysql_num_rows(res) > 0;
    mysql_free_result(res);
    return exists;
}

bool bookExists(MYSQL* conn, int bookID) {
    string q = "SELECT 1 FROM lib WHERE BookID=" + toStr(bookID) + " LIMIT 1;";
    MYSQL_RES* res = runSelect(conn, q);
    if (!res) return false;
    bool exists = mysql_num_rows(res) > 0;
    mysql_free_result(res);
    return exists;
}

int getQuantityForBook(MYSQL* conn, int bookID) {
    string q = "SELECT Quantity FROM lib WHERE BookID=" + toStr(bookID) + " LIMIT 1;";
    MYSQL_RES* res = runSelect(conn, q);
    if (!res) return -1;
    MYSQL_ROW row = mysql_fetch_row(res);
    int qty = row && row[0] ? atoi(row[0]) : -1;
    mysql_free_result(res);
    return qty;
}

double getPriceForBook(MYSQL* conn, int bookID) {
    string q = "SELECT Price FROM lib WHERE BookID=" + toStr(bookID) + " LIMIT 1;";
    MYSQL_RES* res = runSelect(conn, q);
    if (!res) return 0.0;
    MYSQL_ROW row = mysql_fetch_row(res);
    double price = row && row[0] ? atof(row[0]) : 0.0;
    mysql_free_result(res);
    return price;
}

// ---------------- Admin Login ----------------
bool adminLogin(MYSQL* conn) {
    system("cls");
    cout << "=== Admin Login ===\n";
    string username, password;
    cout << "Username: "; getline(cin, username);
    cout << "Password: "; getline(cin, password);

    string q = "SELECT 1 FROM admin WHERE Username='" + escapeString(conn, username) +
               "' AND Password='" + escapeString(conn, password) + "' LIMIT 1;";
    MYSQL_RES* res = runSelect(conn, q);
    if (!res) { pauseAndClear(900); return false; }
    bool ok = mysql_num_rows(res) > 0;
    mysql_free_result(res);

    if (ok) { cout << "Login successful.\n"; pauseAndClear(800); return true; }
    cout << "Invalid credentials.\n"; pauseAndClear(800);
    return false;
}

// ---------------- Add / Delete / List Books ----------------
void addBook(MYSQL* conn) {
    system("cls");
    cout << "=== Add New Book ===\n";
    string name, author, category;
    int quantity = 0;
    double price = 0.0;

    cout << "Book Title: "; getline(cin, name);
    cout << "Author: "; getline(cin, author);
    cout << "Category: "; getline(cin, category);

    cout << "Quantity: ";
    while (!(cin >> quantity)) { cout << "Enter valid integer: "; cin.clear(); cin.ignore(numeric_limits<streamsize>::max(), '\n'); }
    cin.ignore(numeric_limits<streamsize>::max(), '\n');

    cout << "Price: ";
    while (!(cin >> price) || price < 0) { cout << "Enter valid price: "; cin.clear(); cin.ignore(numeric_limits<streamsize>::max(), '\n'); }
    cin.ignore(numeric_limits<streamsize>::max(), '\n');

    string q = "INSERT INTO lib (Name, Author, Category, Quantity, Price) VALUES ('" +
               escapeString(conn, name) + "', '" + escapeString(conn, author) + "', '" +
               escapeString(conn, category) + "', " + toStr(quantity) + ", " + toStr(price) + ");";
    if (mysql_query(conn, q.c_str())) cerr << "Error inserting book: " << mysql_error(conn) << endl;
    else cout << "Book inserted successfully.\n";

    pauseAndClear(1100);
}

void deleteBook(MYSQL* conn) {
    system("cls");
    cout << "=== Delete Book ===\n";
    listBooks(conn);
    cout << "Enter BookID to delete: ";
    int bookID; if (!(cin >> bookID)) { cin.clear(); cin.ignore(numeric_limits<streamsize>::max(), '\n'); cout << "Invalid input.\n"; pauseAndClear(1000); return; }
    cin.ignore(numeric_limits<streamsize>::max(), '\n');

    if (!bookExists(conn, bookID)) { cout << "Book does not exist.\n"; pauseAndClear(1000); return; }

    string qCheck = "SELECT COUNT(*) FROM borrow WHERE BookID=" + toStr(bookID) + " AND Status='Borrowed';";
    MYSQL_RES* res = runSelect(conn, qCheck);
    MYSQL_ROW row = res ? mysql_fetch_row(res) : nullptr;
    int borrowedCount = row && row[0] ? atoi(row[0]) : 0;
    if (res) mysql_free_result(res);

    if (borrowedCount > 0) { cout << "Cannot delete: currently borrowed.\n"; pauseAndClear(1200); return; }

    string qDel = "DELETE FROM lib WHERE BookID=" + toStr(bookID) + ";";
    if (mysql_query(conn, qDel.c_str())) cerr << "Error deleting book: " << mysql_error(conn) << endl;
    else cout << "Book deleted successfully.\n";
    pauseAndClear(1000);
}

void listBooks(MYSQL* conn) {
    cout << "=== Available Books ===\n";
    string q = "SELECT BookID, Name, Author, Category, Quantity, Price, AddedDate FROM lib ORDER BY Name;";
    MYSQL_RES* res = runSelect(conn, q);
    if (!res) { pauseAndClear(800); return; }

    cout << left << setw(6) << "ID" << setw(35) << "Title" << setw(25) << "Author" 
         << setw(25) << "Category" << setw(8) << "Qty" << setw(10) << "Price" 
         << setw(22) << "AddedDate\n" << string(150, '-') << "\n";

    MYSQL_ROW row;
    while ((row = mysql_fetch_row(res))) {
        cout << left << setw(6) << (row[0]?row[0]:"") << setw(35) << (row[1]?row[1]:"")
             << setw(25) << (row[2]?row[2]:"") << setw(25) << (row[3]?row[3]:"")
             << setw(8) << (row[4]?row[4]:"0") << setw(10) << (row[5]?row[5]:"0.00")
             << setw(22) << (row[6]?row[6]:"") << "\n";
    }
    mysql_free_result(res);
    cout << "\nPress Enter to continue..."; cin.ignore(numeric_limits<streamsize>::max(), '\n'); system("cls");
}

// ---------------- Add / Delete / List Students ----------------
void addStudent(MYSQL* conn) {
    system("cls");
    cout << "=== Add New Student ===\n";
    string sid, name, email, phone;
    cout << "Student ID: "; getline(cin, sid);
    cout << "Name: "; getline(cin, name);
    cout << "Email: "; getline(cin, email);
    cout << "Phone: "; getline(cin, phone);

    string q = "INSERT INTO student (StudentID, Name, Email, Phone) VALUES ('" +
               escapeString(conn, sid) + "', '" + escapeString(conn, name) + "', '" +
               escapeString(conn, email) + "', '" + escapeString(conn, phone) + "');";
    if (mysql_query(conn, q.c_str())) cerr << "Error adding student: " << mysql_error(conn) << endl;
    else cout << "Student added successfully.\n";

    pauseAndClear(1000);
}

void deleteStudent(MYSQL* conn) {
    system("cls");
    cout << "=== Delete Student ===\n";
    listStudents(conn);
    cout << "Enter StudentID to delete: ";
    string sid; getline(cin, sid);

    if (!studentExists(conn, sid)) { cout << "Student does not exist.\n"; pauseAndClear(1000); return; }

    string qCheck = "SELECT COUNT(*) FROM borrow WHERE StudentID='" + escapeString(conn, sid) + "' AND Status='Borrowed';";
    MYSQL_RES* res = runSelect(conn, qCheck);
    MYSQL_ROW row = res ? mysql_fetch_row(res) : nullptr;
    int borrowedCount = row && row[0] ? atoi(row[0]) : 0;
    if (res) mysql_free_result(res);

    if (borrowedCount > 0) { cout << "Cannot delete: has borrowed books.\n"; pauseAndClear(1200); return; }

    string qDel = "DELETE FROM student WHERE StudentID='" + escapeString(conn, sid) + "';";
    if (mysql_query(conn, qDel.c_str())) cerr << "Error deleting student: " << mysql_error(conn) << endl;
    else cout << "Student deleted successfully.\n";

    pauseAndClear(1000);
}

void listStudents(MYSQL* conn) {
    cout << "=== Registered Students ===\n";
    string q = "SELECT StudentID, Name, Email, Phone, RegDate FROM student ORDER BY Name;";
    MYSQL_RES* res = runSelect(conn, q);
    if (!res) { pauseAndClear(800); return; }

    cout << left << setw(15) << "StudentID" << setw(25) << "Name" << setw(30) << "Email"
         << setw(15) << "Phone" << setw(20) << "RegDate\n" << string(110, '-') << "\n";

    MYSQL_ROW row;
    while ((row = mysql_fetch_row(res))) {
        cout << left << setw(15) << (row[0]?row[0]:"") << setw(25) << (row[1]?row[1]:"")
             << setw(30) << (row[2]?row[2]:"") << setw(15) << (row[3]?row[3]:"")
             << setw(20) << (row[4]?row[4]:"") << "\n";
    }
    mysql_free_result(res);

    cout << "\nPress Enter to continue..."; cin.ignore(numeric_limits<streamsize>::max(), '\n'); system("cls");
}

// ---------------- Borrow / Return / View Records ----------------
void borrowGeneric(MYSQL* conn, const string& sid) {
    system("cls");
    cout << "=== Borrow Book ===\n";
    listBooks(conn);
    cout << "Enter BookID to borrow: ";
    int bookID; if (!(cin >> bookID)) { cin.clear(); cin.ignore(numeric_limits<streamsize>::max(), '\n'); cout << "Invalid input.\n"; pauseAndClear(1000); return; }
    cin.ignore(numeric_limits<streamsize>::max(), '\n');

    if (!bookExists(conn, bookID)) { cout << "Book does not exist.\n"; pauseAndClear(1000); return; }
    int qty = getQuantityForBook(conn, bookID);
    if (qty <= 0) { cout << "Book out of stock.\n"; pauseAndClear(1000); return; }

    string studentID = sid.empty() ? "" : sid;
    if (studentID.empty()) { cout << "Enter StudentID: "; getline(cin, studentID); }

    string qInsert = "INSERT INTO borrow (StudentID, BookID, DueDate) VALUES ('" + escapeString(conn, studentID) +
                     "', " + toStr(bookID) + ", DATE_ADD(NOW(), INTERVAL 14 DAY));";
    if (mysql_query(conn, qInsert.c_str())) cerr << "Error borrowing book: " << mysql_error(conn) << endl;
    else {
        string qUpdateQty = "UPDATE lib SET Quantity = Quantity - 1 WHERE BookID=" + toStr(bookID) + ";";
        mysql_query(conn, qUpdateQty.c_str());
        cout << "Book borrowed successfully.\n";
    }

    pauseAndClear(1200);
}

void returnGeneric(MYSQL* conn, const string& sid) {
    system("cls");
    cout << "=== Return Book ===\n";
    string studentID = sid.empty() ? "" : sid;
    if (studentID.empty()) { cout << "Enter StudentID: "; getline(cin, studentID); }

    string qList = "SELECT BorrowID, BookID, DueDate FROM borrow WHERE StudentID='" + escapeString(conn, studentID) + "' AND Status='Borrowed';";
    MYSQL_RES* res = runSelect(conn, qList);
    if (!res || mysql_num_rows(res) == 0) { cout << "No borrowed books.\n"; if(res) mysql_free_result(res); pauseAndClear(1000); return; }

    cout << "BorrowID | BookID | DueDate\n" << string(30, '-') << "\n";
    MYSQL_ROW row;
    while ((row = mysql_fetch_row(res))) cout << (row[0]?row[0]:"") << " | " << (row[1]?row[1]:"") << " | " << (row[2]?row[2]:"") << "\n";
    mysql_free_result(res);

    cout << "Enter BorrowID to return: ";
    int borrowID; if (!(cin >> borrowID)) { cin.clear(); cin.ignore(numeric_limits<streamsize>::max(), '\n'); cout << "Invalid input.\n"; pauseAndClear(1000); return; }
    cin.ignore(numeric_limits<streamsize>::max(), '\n');

    string qBook = "SELECT BookID, DueDate FROM borrow WHERE BorrowID=" + toStr(borrowID) + " AND Status='Borrowed';";
    res = runSelect(conn, qBook);
    row = res ? mysql_fetch_row(res) : nullptr;
    if (!row) { cout << "Invalid BorrowID.\n"; if(res) mysql_free_result(res); pauseAndClear(1000); return; }
    int bookID = atoi(row[0]);
    string dueDate = row[1];
    mysql_free_result(res);

    // Fine calculation
    string qReturn = "UPDATE borrow SET ReturnDate=NOW(), Status='Returned', Fine=GREATEST(0, DATEDIFF(NOW(), DueDate)*5) WHERE BorrowID=" + toStr(borrowID) + ";";
    if (mysql_query(conn, qReturn.c_str())) cerr << "Error returning book: " << mysql_error(conn) << endl;

    string qUpdateQty = "UPDATE lib SET Quantity = Quantity + 1 WHERE BookID=" + toStr(bookID) + ";";
    mysql_query(conn, qUpdateQty.c_str());

    cout << "Book returned successfully.\n";
    pauseAndClear(1200);
}

void listBorrowRecords(MYSQL* conn) {
    cout << "=== Borrow Records ===\n";
    string q = "SELECT BorrowID, StudentID, BookID, BorrowDate, DueDate, ReturnDate, Fine, Status FROM borrow ORDER BY BorrowDate DESC;";
    MYSQL_RES* res = runSelect(conn, q);
    if (!res) { pauseAndClear(800); return; }

    cout << left << setw(8) << "BID" << setw(12) << "StudentID" << setw(8) << "BookID"
         << setw(22) << "BorrowDate" << setw(22) << "DueDate" << setw(22) << "ReturnDate"
         << setw(8) << "Fine" << setw(10) << "Status\n" << string(110, '-') << "\n";

    MYSQL_ROW row;
    while ((row = mysql_fetch_row(res))) {
        cout << left
             << setw(8) << (row[0]?row[0]:"") << setw(12) << (row[1]?row[1]:"") << setw(8) << (row[2]?row[2]:"")
             << setw(22) << (row[3]?row[3]:"") << setw(22) << (row[4]?row[4]:"") << setw(22) << (row[5]?row[5]:"")
             << setw(8) << (row[6]?row[6]:"0.00") << setw(10) << (row[7]?row[7]:"") << "\n";
    }
    mysql_free_result(res);

    cout << "\nPress Enter to continue..."; cin.ignore(numeric_limits<streamsize>::max(), '\n'); system("cls");
}

// ---------------- Menus ----------------
void adminMenu(MYSQL* conn) {
    while (true) {
        system("cls");
        cout << "=== ADMIN MENU ===\n";
        cout << "1. Add Book\n2. List Books\n3. Add Student\n4. List Students\n5. Borrow Book\n6. Return Book\n7. View Borrow Records\n";
        cout << "8. Delete Book\n9. Delete Student\n0. Logout\nChoice: ";
        int c; if (!(cin >> c)) { cin.clear(); cin.ignore(numeric_limits<streamsize>::max(), '\n'); continue; }
        cin.ignore(numeric_limits<streamsize>::max(), '\n');
        if (c == 0) break;
        switch(c) {
            case 1: addBook(conn); break;
            case 2: listBooks(conn); break;
            case 3: addStudent(conn); break;
            case 4: listStudents(conn); break;
            case 5: borrowGeneric(conn, ""); break;
            case 6: returnGeneric(conn, ""); break;
            case 7: listBorrowRecords(conn); break;
            case 8: deleteBook(conn); break;
            case 9: deleteStudent(conn); break;
            default: cout << "Invalid choice.\n"; pauseAndClear(800);
        }
    }
}

void studentMenu(MYSQL* conn, const string& sid) {
    while (true) {
        system("cls");
        cout << "=== STUDENT MENU ===\n";
        cout << "1. Borrow Book\n2. Return Book\n3. View My Borrowed Books\n0. Logout\nChoice: ";
        int c; if (!(cin >> c)) { cin.clear(); cin.ignore(numeric_limits<streamsize>::max(), '\n'); continue; }
        cin.ignore(numeric_limits<streamsize>::max(), '\n');
        if (c == 0) break;
        switch(c) {
            case 1: borrowGeneric(conn, sid); break;
            case 2: returnGeneric(conn, sid); break;
            case 3:
            {
                string q = "SELECT BorrowID, BookID, BorrowDate, DueDate, ReturnDate, Fine, Status FROM borrow WHERE StudentID='" + escapeString(conn, sid) + "' ORDER BY BorrowDate DESC;";
                MYSQL_RES* res = runSelect(conn, q);
                if (!res) { pauseAndClear(800); break; }
                cout << left << setw(8) << "BID" << setw(8) << "BookID" << setw(22) << "BorrowDate"
                     << setw(22) << "DueDate" << setw(22) << "ReturnDate" << setw(8) << "Fine" << setw(10) << "Status\n" << string(110,'-') << "\n";
                MYSQL_ROW row;
                while ((row = mysql_fetch_row(res))) {
                    cout << left
                         << setw(8) << (row[0]?row[0]:"") << setw(8) << (row[1]?row[1]:"") << setw(22) << (row[2]?row[2]:"")
                         << setw(22) << (row[3]?row[3]:"") << setw(22) << (row[4]?row[4]:"") << setw(8) << (row[5]?row[5]:"0.00")
                         << setw(10) << (row[6]?row[6]:"") << "\n";
                }
                mysql_free_result(res);
                cout << "\nPress Enter to continue..."; cin.ignore(numeric_limits<streamsize>::max(), '\n'); system("cls");
                break;
            }
            default: cout << "Invalid choice.\n"; pauseAndClear(800);
        }
    }
}

// ---------------- Main ----------------
int main() {
    MYSQL* conn = mysql_init(nullptr);
    if (!conn) { cerr << "MySQL initialization failed!\n"; return 1; }
    if (!mysql_real_connect(conn, HOST, USER, PW, nullptr, PORT, nullptr, 0)) {
        cerr << "Connection failed: " << mysql_error(conn) << endl;
        return 1;
    }

    if (!ensureTables(conn)) { cerr << "DB/Table setup failed!\n"; mysql_close(conn); return 1; }

    while (true) {
        system("cls");
        cout << "=== LIBRARY SYSTEM ===\n";
        cout << "1. Admin Login\n2. Student Login\n0. Exit\nChoice: ";
        int ch; if (!(cin >> ch)) { cin.clear(); cin.ignore(numeric_limits<streamsize>::max(), '\n'); continue; }
        cin.ignore(numeric_limits<streamsize>::max(), '\n');

        if (ch == 0) break;
        switch(ch) {
            case 1: if (adminLogin(conn)) adminMenu(conn); break;
            case 2:
            {
                cout << "Enter StudentID: ";
                string sid; getline(cin, sid);
                if (!studentExists(conn, sid)) { cout << "Student not found.\n"; pauseAndClear(1000); break; }
                studentMenu(conn, sid);
                break;
            }
            default: cout << "Invalid choice.\n"; pauseAndClear(800);
        }
    }

    mysql_close(conn);
    return 0;
}

