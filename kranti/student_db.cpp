/*
 * ╔══════════════════════════════════════════════════════════════╗
 * ║         STUDENT RECORD MANAGEMENT SYSTEM                    ║
 * ║         C Backend  +  C++ Frontend  (Single File)           ║
 * ║                                                              ║
 * ║  Compile:  g++ -std=c++17 -o student_db student_db.cpp      ║
 * ║  Run:      .\student_db.exe        (Windows)                 ║
 * ║            ./student_db            (Linux / Mac)             ║
 * ╚══════════════════════════════════════════════════════════════╝
 *
 *  Features:
 *  ▸ Add / View / Update / Delete students
 *  ▸ List all  |  Search by name  |  Top-3 by marks
 *  ▸ Grade calculator (A/B/C/D/F)
 *  ▸ Class average & statistics
 *  ▸ Binary file persistence  (students.dat)
 *  ▸ Soft delete  |  Duplicate roll-number check
 */

#include <algorithm>
#include <cstring>
#include <cstdio>
#include <iomanip>
#include <iostream>
#include <limits>
#include <numeric>
#include <string>
#include <vector>

/* ══════════════════════════════════════════════════════════════
 *  SECTION 1 ── C DATA STRUCTURE
 * ══════════════════════════════════════════════════════════════ */

#define MAX_NAME 40
#define MAX_DEPT 30
#define DB_FILE  "students.dat"

typedef struct {
    int   roll;
    char  name[MAX_NAME];
    char  dept[MAX_DEPT];
    int   age;
    float marks;        /* 0 – 100 */
    int   is_deleted;   /* 0 = active, 1 = soft-deleted */
} Student;

/* ══════════════════════════════════════════════════════════════
 *  SECTION 2 ── C BACKEND  (fread / fwrite / fseek)
 * ══════════════════════════════════════════════════════════════ */

/* Find byte offset of a record; copy into *out if not NULL.
   Returns -1 when not found.                                 */
static long find_offset(FILE *fp, int roll, Student *out)
{
    Student tmp;
    std::rewind(fp);
    while (std::fread(&tmp, sizeof(Student), 1, fp) == 1) {
        if (tmp.roll == roll) {
            long pos = std::ftell(fp) - (long)sizeof(Student);
            if (out) *out = tmp;
            return pos;
        }
    }
    return -1L;
}

static int add_student(const Student *s)
{
    if (!s || s->roll <= 0) return 0;

    FILE *rfp = std::fopen(DB_FILE, "rb");
    if (rfp) {
        long pos = find_offset(rfp, s->roll, NULL);
        std::fclose(rfp);
        if (pos >= 0) return 0;   /* duplicate roll */
    }

    FILE *fp = std::fopen(DB_FILE, "ab");
    if (!fp) return 0;
    int ok = (std::fwrite(s, sizeof(Student), 1, fp) == 1);
    std::fclose(fp);
    return ok;
}

static int get_student(int roll, Student *out)
{
    if (!out || roll <= 0) return 0;
    FILE *fp = std::fopen(DB_FILE, "rb");
    if (!fp) return 0;
    Student tmp;
    long pos = find_offset(fp, roll, &tmp);
    std::fclose(fp);
    if (pos < 0 || tmp.is_deleted) return 0;
    *out = tmp;
    return 1;
}

static int update_student(int roll, const Student *updated)
{
    if (!updated || roll <= 0) return 0;
    FILE *fp = std::fopen(DB_FILE, "r+b");
    if (!fp) return 0;
    long pos = find_offset(fp, roll, NULL);
    if (pos < 0) { std::fclose(fp); return 0; }
    std::fseek(fp, pos, SEEK_SET);
    int ok = (std::fwrite(updated, sizeof(Student), 1, fp) == 1);
    std::fclose(fp);
    return ok;
}

static int delete_student(int roll)
{
    if (roll <= 0) return 0;
    FILE *fp = std::fopen(DB_FILE, "r+b");
    if (!fp) return 0;
    Student tmp;
    long pos = find_offset(fp, roll, &tmp);
    if (pos < 0) { std::fclose(fp); return 0; }
    tmp.is_deleted = 1;
    std::fseek(fp, pos, SEEK_SET);
    int ok = (std::fwrite(&tmp, sizeof(Student), 1, fp) == 1);
    std::fclose(fp);
    return ok;
}

static int list_students(Student *buf, int max)
{
    if (!buf || max <= 0) return 0;
    FILE *fp = std::fopen(DB_FILE, "rb");
    if (!fp) return 0;
    int cnt = 0;
    Student tmp;
    while (cnt < max && std::fread(&tmp, sizeof(Student), 1, fp) == 1)
        if (!tmp.is_deleted)
            buf[cnt++] = tmp;
    std::fclose(fp);
    return cnt;
}

/* ══════════════════════════════════════════════════════════════
 *  SECTION 3 ── C++ FRONTEND  (class + STL)
 * ══════════════════════════════════════════════════════════════ */

/* ── grade helper ─────────────────────────────────────────── */
static char grade(float m)
{
    if (m >= 90) return 'A';
    if (m >= 75) return 'B';
    if (m >= 60) return 'C';
    if (m >= 40) return 'D';
    return 'F';
}

static std::string grade_label(float m)
{
    if (m >= 90) return "A  Excellent";
    if (m >= 75) return "B  Good";
    if (m >= 60) return "C  Average";
    if (m >= 40) return "D  Pass";
    return "F  Fail";
}

class StudentDB {
public:
    void run();

private:
    /* menu pages */
    void menu_add();
    void menu_view();
    void menu_update();
    void menu_delete();
    void menu_list();
    void menu_search();
    void menu_toppers();
    void menu_stats();

    /* input helpers */
    static int         rd_pos_int  (const std::string &p);
    static int         rd_nonneg   (const std::string &p);
    static float       rd_marks    (const std::string &p);
    static std::string rd_str      (const std::string &p, int maxlen);

    /* display helpers */
    static void bar();
    static void thin_bar();
    static void print_header();
    static void print_row(const Student &s, int rank = 0);
};

/* ── flush ────────────────────────────────────────────────── */
static void flush_cin()
{
    std::cin.clear();
    std::cin.ignore(std::numeric_limits<std::streamsize>::max(), '\n');
}

/* ── input helpers ────────────────────────────────────────── */
int StudentDB::rd_pos_int(const std::string &p)
{
    int v;
    while (true) {
        std::cout << p;
        if (std::cin >> v && v > 0) { flush_cin(); return v; }
        std::cout << "  [!] Enter a positive integer.\n";
        flush_cin();
    }
}

int StudentDB::rd_nonneg(const std::string &p)
{
    int v;
    while (true) {
        std::cout << p;
        if (std::cin >> v && v >= 0) { flush_cin(); return v; }
        std::cout << "  [!] Enter 0 or greater.\n";
        flush_cin();
    }
}

float StudentDB::rd_marks(const std::string &p)
{
    float v;
    while (true) {
        std::cout << p;
        if (std::cin >> v && v >= 0.0f && v <= 100.0f) { flush_cin(); return v; }
        std::cout << "  [!] Marks must be between 0 and 100.\n";
        flush_cin();
    }
}

std::string StudentDB::rd_str(const std::string &p, int maxlen)
{
    std::string v;
    while (true) {
        std::cout << p;
        std::getline(std::cin, v);
        if (!v.empty() && (int)v.size() < maxlen) return v;
        if (v.empty()) std::cout << "  [!] Cannot be empty.\n";
        else           std::cout << "  [!] Too long (max " << maxlen-1 << ").\n";
    }
}

/* ── display ──────────────────────────────────────────────── */
void StudentDB::bar()      { std::cout << std::string(68, '=') << '\n'; }
void StudentDB::thin_bar() { std::cout << std::string(68, '-') << '\n'; }

void StudentDB::print_header()
{
    thin_bar();
    std::cout << std::left
              << std::setw(5)  << "#"
              << std::setw(7)  << "Roll"
              << std::setw(20) << "Name"
              << std::setw(14) << "Dept"
              << std::setw(5)  << "Age"
              << std::setw(8)  << "Marks"
              << std::setw(6)  << "Grade"
              << '\n';
    thin_bar();
}

void StudentDB::print_row(const Student &s, int rank)
{
    std::string rankStr = (rank > 0) ? std::to_string(rank) : "-";
    std::cout << std::left
              << std::setw(5)  << rankStr
              << std::setw(7)  << s.roll
              << std::setw(20) << s.name
              << std::setw(14) << s.dept
              << std::setw(5)  << s.age
              << std::fixed << std::setprecision(1)
              << std::setw(8)  << s.marks
              << std::setw(6)  << grade(s.marks)
              << '\n';
}

/* ── menu actions ─────────────────────────────────────────── */
void StudentDB::menu_add()
{
    std::cout << "\n--- Add Student ---\n";
    Student s{};
    s.roll       = rd_pos_int("  Roll No  : ");
    std::string nm = rd_str("  Name     : ", MAX_NAME);
    std::strncpy(s.name, nm.c_str(), MAX_NAME - 1);
    std::string dp = rd_str("  Dept     : ", MAX_DEPT);
    std::strncpy(s.dept, dp.c_str(), MAX_DEPT - 1);
    s.age        = rd_nonneg("  Age      : ");
    s.marks      = rd_marks ("  Marks    : ");
    s.is_deleted = 0;

    if (add_student(&s)) {
        std::cout << "  [OK] Student added! Grade: " << grade_label(s.marks) << "\n";
    } else {
        std::cout << "  [!] Failed — Roll No already exists.\n";
    }
}

void StudentDB::menu_view()
{
    std::cout << "\n--- View Student ---\n";
    int roll = rd_pos_int("  Roll No: ");
    Student s{};
    if (!get_student(roll, &s)) {
        std::cout << "  [!] Student not found.\n"; return;
    }
    bar();
    std::cout << "  Roll No  : " << s.roll  << "\n"
              << "  Name     : " << s.name  << "\n"
              << "  Dept     : " << s.dept  << "\n"
              << "  Age      : " << s.age   << "\n"
              << "  Marks    : " << std::fixed << std::setprecision(1) << s.marks << " / 100\n"
              << "  Grade    : " << grade_label(s.marks) << "\n";
    bar();
}

void StudentDB::menu_update()
{
    std::cout << "\n--- Update Student ---\n";
    int roll = rd_pos_int("  Roll No to update: ");
    Student ex{};
    if (!get_student(roll, &ex)) {
        std::cout << "  [!] Student not found.\n"; return;
    }

    Student up = ex;
    std::cout << "  (Press Enter to keep current value)\n";

    std::cout << "  New name [" << ex.name << "]: ";
    std::string nm; std::getline(std::cin, nm);
    if (!nm.empty() && (int)nm.size() < MAX_NAME)
        std::strncpy(up.name, nm.c_str(), MAX_NAME - 1);

    std::cout << "  New dept [" << ex.dept << "]: ";
    std::string dp; std::getline(std::cin, dp);
    if (!dp.empty() && (int)dp.size() < MAX_DEPT)
        std::strncpy(up.dept, dp.c_str(), MAX_DEPT - 1);

    std::cout << "  New age [" << ex.age << "]: ";
    std::string ag; std::getline(std::cin, ag);
    if (!ag.empty()) {
        try { int a = std::stoi(ag); if (a > 0) up.age = a; } catch(...) {}
    }

    std::cout << "  New marks [" << std::fixed << std::setprecision(1)
              << ex.marks << "]: ";
    std::string mk; std::getline(std::cin, mk);
    if (!mk.empty()) {
        try {
            float m = std::stof(mk);
            if (m >= 0.0f && m <= 100.0f) up.marks = m;
            else std::cout << "  [!] Marks kept unchanged.\n";
        } catch(...) {}
    }

    update_student(roll, &up)
        ? std::cout << "  [OK] Updated! New grade: " << grade_label(up.marks) << "\n"
        : std::cout << "  [!] Update failed.\n";
}

void StudentDB::menu_delete()
{
    std::cout << "\n--- Delete Student ---\n";
    int roll = rd_pos_int("  Roll No to delete: ");
    delete_student(roll)
        ? std::cout << "  [OK] Student " << roll << " deleted.\n"
        : std::cout << "  [!] Not found.\n";
}

void StudentDB::menu_list()
{
    std::cout << "\n--- All Students ---\n";
    const int MAX = 500;
    Student raw[MAX];
    int cnt = list_students(raw, MAX);
    if (cnt == 0) { std::cout << "  (no students)\n"; return; }

    /* STL: sort by roll number */
    std::vector<Student> v(raw, raw + cnt);
    std::sort(v.begin(), v.end(),
              [](const Student &a, const Student &b){ return a.roll < b.roll; });

    print_header();
    int i = 1;
    for (const auto &s : v) print_row(s, i++);
    thin_bar();
    std::cout << "  Total students: " << cnt << "\n";
}

void StudentDB::menu_search()
{
    std::cout << "\n--- Search by Name ---\n";
    std::cout << "  Enter name (or part of name): ";
    std::string key; std::getline(std::cin, key);

    /* lowercase key */
    std::string lkey = key;
    std::transform(lkey.begin(), lkey.end(), lkey.begin(), ::tolower);

    const int MAX = 500;
    Student raw[MAX];
    int cnt = list_students(raw, MAX);

    std::vector<Student> found;
    for (int i = 0; i < cnt; i++) {
        std::string lname = raw[i].name;
        std::transform(lname.begin(), lname.end(), lname.begin(), ::tolower);
        if (lname.find(lkey) != std::string::npos)
            found.push_back(raw[i]);
    }

    if (found.empty()) { std::cout << "  No match found.\n"; return; }

    std::cout << "  Found " << found.size() << " result(s):\n";
    print_header();
    int i = 1;
    for (const auto &s : found) print_row(s, i++);
    thin_bar();
}

void StudentDB::menu_toppers()
{
    std::cout << "\n--- Top 3 Students by Marks ---\n";
    const int MAX = 500;
    Student raw[MAX];
    int cnt = list_students(raw, MAX);
    if (cnt == 0) { std::cout << "  (no students)\n"; return; }

    /* STL: sort descending by marks */
    std::vector<Student> v(raw, raw + cnt);
    std::sort(v.begin(), v.end(),
              [](const Student &a, const Student &b){ return a.marks > b.marks; });

    int show = std::min((int)v.size(), 3);
    bar();
    std::cout << "  🏆  TOPPERS BOARD\n";
    print_header();
    for (int i = 0; i < show; i++) print_row(v[i], i + 1);
    thin_bar();
}

void StudentDB::menu_stats()
{
    std::cout << "\n--- Class Statistics ---\n";
    const int MAX = 500;
    Student raw[MAX];
    int cnt = list_students(raw, MAX);
    if (cnt == 0) { std::cout << "  (no students)\n"; return; }

    std::vector<float> marks;
    int grades[5] = {}; /* A B C D F */
    for (int i = 0; i < cnt; i++) {
        marks.push_back(raw[i].marks);
        char g = grade(raw[i].marks);
        if      (g == 'A') grades[0]++;
        else if (g == 'B') grades[1]++;
        else if (g == 'C') grades[2]++;
        else if (g == 'D') grades[3]++;
        else               grades[4]++;
    }

    float avg = std::accumulate(marks.begin(), marks.end(), 0.0f) / cnt;
    float hi  = *std::max_element(marks.begin(), marks.end());
    float lo  = *std::min_element(marks.begin(), marks.end());

    bar();
    std::cout << std::fixed << std::setprecision(1);
    std::cout << "  Total Students : " << cnt  << "\n"
              << "  Average Marks  : " << avg  << "\n"
              << "  Highest Marks  : " << hi   << "\n"
              << "  Lowest Marks   : " << lo   << "\n";
    thin_bar();
    std::cout << "  Grade A (90-100) : " << grades[0] << " students\n"
              << "  Grade B (75-89)  : " << grades[1] << " students\n"
              << "  Grade C (60-74)  : " << grades[2] << " students\n"
              << "  Grade D (40-59)  : " << grades[3] << " students\n"
              << "  Grade F (0-39)   : " << grades[4] << " students\n";
    bar();
}

/* ── main event loop ──────────────────────────────────────── */
void StudentDB::run()
{
    bar();
    std::cout << "       STUDENT RECORD MANAGEMENT SYSTEM\n";
    bar();

    while (true) {
        std::cout << "\n  1. Add Student\n"
                     "  2. View Student\n"
                     "  3. Update Student\n"
                     "  4. Delete Student\n"
                     "  5. List All Students\n"
                     "  6. Search by Name\n"
                     "  7. Top 3 Toppers\n"
                     "  8. Class Statistics\n"
                     "  9. Exit\n"
                     "  Choice: ";

        int ch;
        if (!(std::cin >> ch)) { flush_cin(); continue; }
        flush_cin();

        switch (ch) {
            case 1: menu_add();     break;
            case 2: menu_view();    break;
            case 3: menu_update();  break;
            case 4: menu_delete();  break;
            case 5: menu_list();    break;
            case 6: menu_search();  break;
            case 7: menu_toppers(); break;
            case 8: menu_stats();   break;
            case 9: std::cout << "  Goodbye!\n"; return;
            default: std::cout << "  [!] Invalid choice.\n";
        }
    }
}

/* ══════════════════════════════════════════════════════════════
 *  SECTION 4 ── ENTRY POINT
 * ══════════════════════════════════════════════════════════════ */

int main()
{
    StudentDB db;
    db.run();
    return 0;
}
