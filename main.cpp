#include <iostream>
#include <fstream>
#include <vector>
#include <string>
#include <algorithm>
#include <ctime>
#include <cstdlib>
#include <iomanip>
#include <sstream>
#include <map>
#include <limits>
#include <cstdio>

#include <cctype>

#ifdef _WIN32
#include <io.h>
#else
#include <unistd.h>
#endif

#include "exam_utils.h"

using namespace std;

// Clears the console on both Windows and Unix-like systems. Skipped when
// output is redirected (pipes, log files, the smoke test) so it doesn't
// spill escape codes or "TERM not set" warnings into the output.
void clearScreen()
{
#ifdef _WIN32
    if (_isatty(_fileno(stdout)))
        system("cls");
#else
    if (isatty(fileno(stdout)))
        system("clear");
#endif
}

// Waits for the user to press Enter before returning to a menu.
void pressEnterToContinue()
{
    cout << "\nPress Enter to continue...";
    cin.ignore();
    cin.get();
}


// Writes lines to path via a sibling .tmp file, then replaces the
// original. Avoids leaving a half-written students.txt if the process
// is interrupted mid-save. Existing temp.txt leftovers from older
// builds are no longer used.
bool rewriteLines(const string &path, const vector<string> &lines)
{
    const string tmp = path + ".tmp";
    ofstream out(tmp);
    if (!out)
        return false;
    for (const string &line : lines)
        out << line << '\n';
    out.close();
    if (!out)
    {
        remove(tmp.c_str());
        return false;
    }
    remove(path.c_str());
    if (rename(tmp.c_str(), path.c_str()) != 0)
    {
        remove(tmp.c_str());
        return false;
    }
    return true;
}

// Reads an integer, re-prompting on bad input. Exits if stdin is closed,
// so a failed read can never leave a menu looping forever.
int readInt(const string &retryPrompt = "Invalid input. Enter number: ")
{
    int value;
    while (!(cin >> value))
    {
        if (cin.eof())
        {
            cout << "\nInput closed. Exiting." << endl;
            exit(0);
        }
        cout << retryPrompt;
        cin.clear();
        cin.ignore(numeric_limits<streamsize>::max(), '\n');
    }
    return value;
}

// Reads one answer letter A-D (case-insensitive), re-prompting on anything
// else. Exits if stdin is closed so the loop can't spin forever on EOF.
char readAnswerChoice(const string &prompt)
{
    string token;
    while (true)
    {
        cout << prompt;
        if (!(cin >> token))
        {
            cout << "\nInput closed. Exiting." << endl;
            exit(0);
        }
        if (token.size() == 1)
        {
            char c = (char)toupper((unsigned char)token[0]);
            if (c >= 'A' && c <= 'D')
                return c;
        }
        cout << "Please enter A, B, C or D." << endl;
    }
}

class Question
{
private:
    int questionID;
    string questionText;
    string optionA, optionB, optionC, optionD;
    char correctAnswer;

public:
    Question() : questionID(0), correctAnswer('A') {}
    Question(int id, string text, string a, string b, string c, string d, char correct)
        : questionID(id), questionText(text), optionA(a), optionB(b), optionC(c), optionD(d), correctAnswer(correct) {}

    void setQuestion(int id, string text, string a, string b, string c, string d, char correct)
    {
        questionID = id;
        questionText = text;
        optionA = a;
        optionB = b;
        optionC = c;
        optionD = d;
        correctAnswer = correct;
    }

    int getQuestionID() const { return questionID; }
    string getQuestionText() const { return questionText; }
    string getOptionA() const { return optionA; }
    string getOptionB() const { return optionB; }
    string getOptionC() const { return optionC; }
    string getOptionD() const { return optionD; }
    char getCorrectAnswer() const { return correctAnswer; }

    void displayQuestion() const
    {
        cout << "\nQ" << questionID << ": " << questionText << endl;
        cout << "  A) " << optionA << endl;
        cout << "  B) " << optionB << endl;
        cout << "  C) " << optionC << endl;
        cout << "  D) " << optionD << endl;
    }
};

// Reads questions.txt (7 lines per question: id, text, options A-D, answer).
// Shared by Admin and Student so both parse the file the same way.
vector<Question> loadQuestionBank(const string &path = "questions.txt")
{
    vector<Question> bank;
    ifstream file(path);
    if (!file.is_open())
        return bank;

    int id;
    string text, a, b, c, d;
    char correct;
    while (file >> id)
    {
        // Drop any trailing junk on the ID line, then read the six text fields.
        file.ignore(numeric_limits<streamsize>::max(), '\n');
        if (!getline(file, text) || !getline(file, a) || !getline(file, b) ||
            !getline(file, c) || !getline(file, d) || !(file >> correct))
            break; // truncated record at end of file
        file.ignore(numeric_limits<streamsize>::max(), '\n');

        correct = static_cast<char>(toupper(static_cast<unsigned char>(correct)));
        text = trim(text);
        a = trim(a);
        b = trim(b);
        c = trim(c);
        d = trim(d);

        // Skip unusable rows so a hand-edited file can't poison a whole exam.
        if (id <= 0 || correct < 'A' || correct > 'D' ||
            text.empty() || a.empty() || b.empty() || c.empty() || d.empty())
            continue;

        bool duplicate = false;
        for (const auto &q : bank)
        {
            if (q.getQuestionID() == id)
            {
                duplicate = true;
                break;
            }
        }
        if (duplicate)
            continue;

        bank.push_back(Question(id, text, a, b, c, d, correct));
    }
    return bank;
}

class User
{
protected:
    string username;
    string password;
    string fullName;
    string userType;

public:
    User() : username(""), password(""), fullName(""), userType("") {}
    User(string uname, string pass, string fname, string type)
        : username(uname), password(pass), fullName(fname), userType(type) {}

    virtual ~User() {}

    string getUsername() const { return username; }
    string getFullName() const { return fullName; }
    string getUserType() const { return userType; }

    virtual bool login(string inputUsername, string inputPassword)
    {
        return (username == inputUsername && password == processPassword(inputPassword));
    }

    virtual void showMenu() = 0;
};

class Admin : public User
{
private:
    vector<Question> questionBank;

    void loadQuestions()
    {
        questionBank = loadQuestionBank();
    }

    // Returns false if the question bank could not be written. Goes through
    // rewriteLines (temp file + rename) so an interrupted save can't leave a
    // truncated questions.txt behind.
    bool saveQuestions()
    {
        vector<string> lines;
        lines.reserve(questionBank.size() * 7);
        for (const auto &q : questionBank)
        {
            lines.push_back(to_string(q.getQuestionID()));
            lines.push_back(q.getQuestionText());
            lines.push_back(q.getOptionA());
            lines.push_back(q.getOptionB());
            lines.push_back(q.getOptionC());
            lines.push_back(q.getOptionD());
            lines.push_back(string(1, q.getCorrectAnswer()));
        }
        return rewriteLines("questions.txt", lines);
    }

    void addQuestion()
    {
        clearScreen();
        cout << "\n=== Add New Question ===" << endl;

        cout << "Enter Question ID: ";
        int id = readInt("Invalid input. Please enter a number: ");
        cin.ignore();
        if (id <= 0)
        {
            cout << "Question ID must be a positive number." << endl;
            return;
        }

        for (const auto &q : questionBank)
        {
            if (q.getQuestionID() == id)
            {
                cout << "Question with this ID already exists!" << endl;
                return;
            }
        }

        string text, a, b, c, d;
        char correct;

        cout << "Enter Question Text: ";
        getline(cin, text);
        cout << "Enter Option A: ";
        getline(cin, a);
        cout << "Enter Option B: ";
        getline(cin, b);
        cout << "Enter Option C: ";
        getline(cin, c);
        cout << "Enter Option D: ";
        getline(cin, d);

        // Each field is one line in questions.txt; an empty line would make
        // the question unreadable for students.
        for (string *field : {&text, &a, &b, &c, &d})
            *field = trim(*field);
        if (text.empty() || a.empty() || b.empty() || c.empty() || d.empty())
        {
            cout << "Question text and all four options are required." << endl;
            return;
        }

        correct = readAnswerChoice("Enter Correct Answer (A/B/C/D): ");

        questionBank.push_back(Question(id, text, a, b, c, d, correct));
        if (!saveQuestions())
        {
            questionBank.pop_back();
            cout << "Could not save the question. Check that the folder is writable." << endl;
            return;
        }
        cout << "\nQuestion added successfully!" << endl;
    }

    void viewAllQuestions()
    {
        clearScreen();
        cout << "\n=== All Questions in Bank ===" << endl;

        if (questionBank.empty())
        {
            cout << "No questions in the bank!" << endl;
            return;
        }

        for (const auto &q : questionBank)
            q.displayQuestion();
    }

    // True if exams.txt already has an exam with this name. Students look
    // exams up by name, so a duplicate would shadow the original.
    bool examExists(const string &examName)
    {
        ifstream file("exams.txt");
        string line;
        ExamRecord rec;
        while (getline(file, line))
        {
            if (parseExamLine(line, rec) && rec.name == examName)
                return true;
        }
        return false;
    }

    void setPaper()
    {
        clearScreen();
        cout << "\n=== Set Paper (Create Exam) ===" << endl;

        if (questionBank.empty())
        {
            cout << "No questions available!" << endl;
            return;
        }

        string examName;
        cout << "Enter Exam Name: ";
        cin.ignore();
        getline(cin, examName);
        examName = trim(examName);
        if (!isValidRecordField(examName))
        {
            cout << "Exam name must not be empty or contain '|'." << endl;
            return;
        }
        if (examExists(examName))
        {
            cout << "An exam named '" << examName << "' already exists!" << endl;
            return;
        }

        viewAllQuestions();

        cout << "\nEnter the Question IDs separated by commas: ";
        string idInput;
        getline(cin, idInput);

        // Keep only IDs that exist in the bank; parseIdList already drops
        // malformed entries and duplicates (so "1,1" can't double-count).
        vector<int> questionIDs;
        for (int id : parseIdList(idInput))
        {
            for (const auto &q : questionBank)
            {
                if (q.getQuestionID() == id)
                {
                    questionIDs.push_back(id);
                    break;
                }
            }
        }
        int numQuestions = (int)questionIDs.size();

        if (questionIDs.empty())
        {
            cout << "No valid questions selected!" << endl;
            return;
        }

        ofstream file("exams.txt", ios::app);
        if (!file.is_open())
        {
            cout << "Could not save the exam. Check that the folder is writable." << endl;
            return;
        }
        file << formatExamLine({examName, numQuestions, questionIDs}) << endl;
        file.close();
        if (!file)
        {
            cout << "Could not save the exam. Check that the folder is writable." << endl;
            return;
        }
        cout << "\nExam '" << examName << "' set successfully!" << endl;
    }

    void assignQuizToStudent()
    {
        clearScreen();
        cout << "\n=== Assign Exam to Student ===" << endl;

        ifstream examsFile("exams.txt");
        if (!examsFile.is_open())
        {
            cout << "No exams available!" << endl;
            return;
        }

        vector<string> exams;
        string line;
        int count = 1;
        cout << "Available Exams:" << endl;
        ExamRecord examRec;
        while (getline(examsFile, line))
        {
            if (!parseExamLine(line, examRec))
                continue;
            cout << count << ". " << examRec.name << endl;
            exams.push_back(examRec.name);
            count++;
        }
        examsFile.close();

        if (exams.empty())
        {
            cout << "No exams found!" << endl;
            return;
        }

        cout << "Select Exam: ";
        int examChoice = readInt();
        if (examChoice < 1 || examChoice > (int)exams.size())
        {
            cout << "Invalid selection." << endl;
            return;
        }
        string selectedExam = exams[examChoice - 1];

        ifstream studentsFile("students.txt");
        if (!studentsFile.is_open())
        {
            cout << "No students found." << endl;
            return;
        }

        vector<string> students;
        count = 1;
        cout << "\nAvailable Students:" << endl;
        StudentRecord studentRec;
        while (getline(studentsFile, line))
        {
            if (!parseStudentLine(line, studentRec))
                continue;
            cout << count << ". " << studentRec.username << " (" << studentRec.fullName << ")" << endl;
            students.push_back(studentRec.username);
            count++;
        }
        studentsFile.close();

        if (students.empty())
        {
            cout << "No students found." << endl;
            return;
        }

        cout << "Select Student: ";
        int studentChoice = readInt();
        if (studentChoice < 1 || studentChoice > (int)students.size())
        {
            cout << "Invalid selection." << endl;
            return;
        }
        string selectedStudent = students[studentChoice - 1];

        // Skip duplicates: a repeated line would list the exam twice as pending.
        // parseAssignmentLine trims a trailing CR so Windows-saved files still match.
        {
            ifstream existing("assignments.txt");
            string assigned;
            AssignmentRecord rec;
            while (getline(existing, assigned))
            {
                if (parseAssignmentLine(assigned, rec) &&
                    rec.student == selectedStudent && rec.exam == selectedExam)
                {
                    cout << "\n" << selectedStudent << " is already assigned '" << selectedExam << "'." << endl;
                    return;
                }
            }
        }

        ofstream assignFile("assignments.txt", ios::app);
        if (!assignFile.is_open())
        {
            cout << "Could not save the assignment. Check that the folder is writable." << endl;
            return;
        }
        assignFile << formatAssignmentLine({selectedStudent, selectedExam}) << endl;
        assignFile.close();
        if (!assignFile)
        {
            cout << "Could not save the assignment. Check that the folder is writable." << endl;
            return;
        }
        cout << "\nAssigned successfully!" << endl;
    }

    void viewStudentMarks()
    {
        clearScreen();
        cout << "\n=== All Students' Marks ===" << endl;

        ifstream file("marks.txt");
        if (!file.is_open())
        {
            cout << "No marks record found!" << endl;
            return;
        }

        string line;
        cout << left << setw(20) << "Student" << setw(30) << "Exam" << setw(10) << "Score" << endl;
        cout << string(60, '-') << endl;

        MarkRecord rec;
        bool found = false;
        while (getline(file, line))
        {
            if (!parseMarkLine(line, rec))
                continue;
            cout << left << setw(20) << rec.student << setw(30) << rec.exam << setw(10) << rec.score << endl;
            found = true;
        }
        file.close();
        if (!found)
            cout << "No marks recorded yet." << endl;
    }

    void addStudent()
    {
        clearScreen();
        cout << "\n--- Add Student ---" << endl;

        string username, password, fullName;
        cout << "Enter Student Username: ";
        cin >> username;
        if (!isValidUsername(username))
        {
            cout << "Username must be 1-32 characters, with no spaces or '|', and cannot be 'admin'." << endl;
            return;
        }

        ifstream check("students.txt");
        if (check.is_open())
        {
            string line;
            StudentRecord existing;
            while (getline(check, line))
            {
                if (parseStudentLine(line, existing) && existing.username == username)
                {
                    cout << "Student username already exists!" << endl;
                    check.close();
                    return;
                }
            }
            check.close();
        }

        cout << "Enter Password: ";
        cin >> password;
        if (!isAcceptablePassword(password))
        {
            cout << "Password must be 3-64 characters and cannot use characters that can't be stored (e.g. an apostrophe)." << endl;
            return;
        }
        cout << "Enter Full Name: ";
        cin.ignore();
        getline(cin, fullName);
        fullName = trim(fullName);
        if (fullName.empty() || fullName.size() > 80)
        {
            cout << "Full name is required and must be at most 80 characters." << endl;
            return;
        }

        ofstream file("students.txt", ios::app);
        if (!file.is_open())
        {
            cout << "Could not save the student. Check that the folder is writable." << endl;
            return;
        }
        file << formatStudentLine({username, processPassword(password), fullName}) << endl;
        file.close();
        if (!file)
        {
            cout << "Could not save the student. Check that the folder is writable." << endl;
            return;
        }
        cout << "Student added successfully!" << endl;
    }

    // Drops every assignments.txt line for this student so a re-created
    // account with the same username doesn't inherit old exams.
    void removeAssignmentsFor(const string &username)
    {
        ifstream in("assignments.txt");
        if (!in.is_open())
            return;
        vector<string> kept;
        string line;
        AssignmentRecord rec;
        while (getline(in, line))
        {
            if (!parseAssignmentLine(line, rec))
            {
                if (!trim(line).empty())
                    kept.push_back(line);
                continue;
            }
            if (rec.student != username)
                kept.push_back(formatAssignmentLine(rec));
        }
        in.close();

        if (!rewriteLines("assignments.txt", kept))
            cout << "Could not update assignments.txt." << endl;
    }

    void removeStudent()
    {
        clearScreen();
        cout << "\n--- Remove Student ---" << endl;

        string username;
        cout << "Enter Student Username: ";
        cin >> username;

        ifstream file("students.txt");
        if (!file.is_open())
        {
            cout << "No students registered." << endl;
            return;
        }
        string line;
        StudentRecord rec;
        vector<string> kept;
        bool found = false;

        while (getline(file, line))
        {
            if (!parseStudentLine(line, rec))
                continue;
            if (rec.username != username)
                kept.push_back(formatStudentLine(rec));
            else
                found = true;
        }
        file.close();

        if (!found)
        {
            cout << "Student not found!" << endl;
            return;
        }
        if (!rewriteLines("students.txt", kept))
        {
            cout << "Could not update students.txt." << endl;
            return;
        }
        removeAssignmentsFor(username);
        cout << "Student removed!" << endl;
    }

    void viewAllStudents()
    {
        clearScreen();
        cout << "\n--- All Students ---" << endl;

        ifstream file("students.txt");
        if (!file.is_open())
        {
            cout << "No students registered." << endl;
            return;
        }

        string line;
        StudentRecord rec;
        cout << left << setw(20) << "Username" << "Full Name" << endl;
        cout << string(40, '-') << endl;

        while (getline(file, line))
        {
            if (!parseStudentLine(line, rec))
                continue;
            cout << left << setw(20) << rec.username << rec.fullName << endl;
        }
        file.close();
    }

    void manageStudentAccounts()
    {
        int choice;
        while (true)
        {
            clearScreen();
            cout << "\n=== Manage Student Accounts ===" << endl;
            cout << "1. Add Student" << endl;
            cout << "2. Remove Student" << endl;
            cout << "3. View All Students" << endl;
            cout << "4. Back" << endl;
            cout << "Enter choice: ";
            choice = readInt();

            switch (choice)
            {
            case 1:
                addStudent();
                break;
            case 2:
                removeStudent();
                break;
            case 3:
                viewAllStudents();
                break;
            case 4:
                return;
            default:
                cout << "Invalid choice!" << endl;
            }
            if (choice != 4)
                pressEnterToContinue();
        }
    }

public:
    Admin(string uname, string pass, string fname) : User(uname, pass, fname, "Admin")
    {
        loadQuestions();
    }

    void showMenu() override
    {
        // The Admin object lives for the whole session, so re-read the bank
        // on every login to pick up edits made to questions.txt meanwhile.
        loadQuestions();
        int choice;
        while (true)
        {
            clearScreen();
            cout << "\n--- Admin Menu ---" << endl;
            cout << "1. Add Question" << endl;
            cout << "2. Set Paper" << endl;
            cout << "3. Assign Exam" << endl;
            cout << "4. View Students' Marks" << endl;
            cout << "5. Manage Students" << endl;
            cout << "6. Logout" << endl;
            cout << "7. View Questions" << endl;
            cout << "Enter choice: ";

            choice = readInt();

            switch (choice)
            {
            case 1:
                addQuestion();
                break;
            case 2:
                setPaper();
                break;
            case 3:
                assignQuizToStudent();
                break;
            case 4:
                viewStudentMarks();
                break;
            case 5:
                manageStudentAccounts();
                break;
            case 6:
                return;
            case 7:
                viewAllQuestions();
                break;
            default:
                cout << "Invalid choice!" << endl;
            }
            if (choice != 6)
                pressEnterToContinue();
        }
    }
};

class Student : public User
{
private:
    vector<Question> allQuestions;

    void loadAllQuestions()
    {
        allQuestions = loadQuestionBank();
    }

    map<string, bool> getCompletedExams()
    {
        map<string, bool> completed;
        ifstream marksFile("marks.txt");
        if (marksFile.is_open())
        {
            string line;
            MarkRecord rec;
            while (getline(marksFile, line))
            {
                if (parseMarkLine(line, rec) && rec.student == this->username)
                    completed[rec.exam] = true;
            }
            marksFile.close();
        }
        return completed;
    }

    // Returns this student's assigned exams in file order. A hand-edited or
    // old assignments.txt may repeat a line; each exam is listed only once
    // so it can't show up twice as pending.
    vector<string> getAssignedExams()
    {
        vector<string> assigned;
        ifstream assignFile("assignments.txt");
        if (assignFile.is_open())
        {
            string line;
            AssignmentRecord rec;
            while (getline(assignFile, line))
            {
                if (parseAssignmentLine(line, rec) && rec.student == this->username &&
                    find(assigned.begin(), assigned.end(), rec.exam) == assigned.end())
                    assigned.push_back(rec.exam);
            }
            assignFile.close();
        }
        return assigned;
    }

    void takeExam()
    {
        clearScreen();
        cout << "\n=== Take Exam ===" << endl;

        vector<string> assignedExams = getAssignedExams();
        map<string, bool> completedExams = getCompletedExams();

        vector<string> pendingExams;
        for (const string &exam : assignedExams)
            if (completedExams.find(exam) == completedExams.end())
                pendingExams.push_back(exam);

        if (pendingExams.empty())
        {
            cout << "You have no pending exams." << endl;
            return;
        }

        cout << "Your pending exams:" << endl;
        for (size_t i = 0; i < pendingExams.size(); ++i)
            cout << (i + 1) << ". " << pendingExams[i] << endl;

        cout << "Select Exam (0 to cancel): ";
        int choice = readInt();
        if (choice <= 0 || choice > (int)pendingExams.size())
            return;

        string selectedExamName = pendingExams[choice - 1];

        ifstream examsFile("exams.txt");
        if (!examsFile.is_open())
        {
            cout << "Cannot open exams file." << endl;
            return;
        }

        string line;
        ExamRecord examRec;
        bool foundExam = false;
        while (getline(examsFile, line))
        {
            if (parseExamLine(line, examRec) && examRec.name == selectedExamName)
            {
                foundExam = true;
                break;
            }
        }
        examsFile.close();

        if (!foundExam)
        {
            cout << "Error: Exam not found." << endl;
            return;
        }

        // The stored count is ignored; the exam is sized by the questions
        // that still exist in the bank.
        loadAllQuestions();
        if (allQuestions.empty())
        {
            cout << "Question bank empty." << endl;
            return;
        }

        vector<Question> examQuestions;
        for (int id : examRec.questionIds)
        {
            for (const auto &q : allQuestions)
                if (q.getQuestionID() == id)
                    examQuestions.push_back(q);
        }

        if (examQuestions.empty())
        {
            cout << "This exam has no questions left in the bank. Ask the admin to fix it." << endl;
            return;
        }

        int numQuestions = (int)examQuestions.size();
        int score = 0;
        cout << "\n========== " << selectedExamName << " ==========" << endl;
        cout << "Total Questions: " << numQuestions << endl;
        cout << "Time limit: " << countWithUnit(numQuestions, "minute") << endl;

        time_t startTime = time(0);
        time_t timeLimit = numQuestions * 60;

        for (size_t i = 0; i < examQuestions.size(); ++i)
        {
            time_t currentTime = time(0);
            if (currentTime - startTime > timeLimit)
            {
                cout << "\nTime's up!" << endl;
                break;
            }

            // Show the remaining time so students can pace themselves.
            cout << "\n[Time left: " << formatClock(static_cast<long>(timeLimit - (currentTime - startTime)))
                 << " | Question " << (i + 1) << " of " << numQuestions << "]";
            examQuestions[i].displayQuestion();
            char answer = readAnswerChoice("Your answer (A/B/C/D): ");

            // The check above only runs before showing a question, so an
            // answer typed after the deadline must not be counted.
            if (time(0) - startTime > timeLimit)
            {
                cout << "\nTime's up! That answer arrived after the time limit." << endl;
                break;
            }

            if (answer == examQuestions[i].getCorrectAnswer())
            {
                score++;
                cout << "Correct!" << endl;
            }
            else
            {
                cout << "Wrong! Correct: " << examQuestions[i].getCorrectAnswer() << endl;
            }
        }

        cout << "\n========== RESULTS ==========" << endl;
        cout << "Your Score: " << score << "/" << numQuestions << endl;
        double percentage = (double)score / numQuestions * 100;
        cout << "Percentage: " << fixed << setprecision(2) << percentage << "%" << endl;

        ofstream marksFile("marks.txt", ios::app);
        if (!marksFile.is_open())
        {
            cout << "Warning: could not save your score to marks.txt." << endl;
        }
        else
        {
            marksFile << formatMarkLine({this->username, selectedExamName, score}) << endl;
            marksFile.close();
            if (!marksFile)
                cout << "Warning: could not save your score to marks.txt." << endl;
        }
    }

    void viewMarks()
    {
        clearScreen();
        cout << "\n=== View My Marks ===" << endl;

        ifstream file("marks.txt");
        if (!file.is_open())
        {
            cout << "No marks record found!" << endl;
            return;
        }

        string line;
        cout << left << setw(30) << "Exam" << setw(10) << "Score" << endl;
        cout << string(40, '-') << endl;

        bool found = false;
        MarkRecord rec;
        while (getline(file, line))
        {
            if (parseMarkLine(line, rec) && rec.student == this->username)
            {
                cout << left << setw(30) << rec.exam << setw(10) << rec.score << endl;
                found = true;
            }
        }
        file.close();

        if (!found)
            cout << "You have not attempted any exams yet." << endl;
    }

    void viewAssignedExams()
    {
        clearScreen();
        cout << "\n=== View Assigned Exams ===" << endl;

        vector<string> assignedExams = getAssignedExams();
        if (assignedExams.empty())
        {
            cout << "No exams assigned to you." << endl;
            return;
        }

        map<string, bool> completedExams = getCompletedExams();

        cout << left << setw(30) << "Exam Name" << "Status" << endl;
        cout << string(40, '-') << endl;

        for (const string &exam : assignedExams)
        {
            string status = "Pending";
            if (completedExams.find(exam) != completedExams.end())
                status = "Completed";
            cout << left << setw(30) << exam << status << endl;
        }
    }

public:
    Student(string uname, string pass, string fname) : User(uname, pass, fname, "Student") {}

    void showMenu() override
    {
        int choice;
        while (true)
        {
            clearScreen();
            cout << "\n--- Student Menu ---" << endl;
            cout << "1. Take Exam" << endl;
            cout << "2. View My Marks" << endl;
            cout << "3. View Assigned Exams" << endl;
            cout << "4. Logout" << endl;
            cout << "Enter choice: ";

            choice = readInt();

            switch (choice)
            {
            case 1:
                takeExam();
                break;
            case 2:
                viewMarks();
                break;
            case 3:
                viewAssignedExams();
                break;
            case 4:
                return;
            default:
                cout << "Invalid choice!" << endl;
            }
            if (choice != 4)
                pressEnterToContinue();
        }
    }
};

// The admin password comes from the EXAM_ADMIN_PASSWORD environment variable
// when it is set and non-empty, so a deployment doesn't have to keep the
// well-known default. Falls back to "admin123" for local use.
string adminPassword()
{
    const char *fromEnv = getenv("EXAM_ADMIN_PASSWORD");
    if (fromEnv != nullptr && *fromEnv != '\0')
        return fromEnv;
    return "admin123";
}

class AuthenticationManager
{
private:
    Admin adminUser;
    vector<Student> students;

public:
    AuthenticationManager() : adminUser("admin", processPassword(adminPassword()), "Admin User")
    {
        loadStudents();
    }

    void loadStudents()
    {
        students.clear();
        ifstream file("students.txt");
        if (file.is_open())
        {
            string line;
            StudentRecord rec;
            while (getline(file, line))
            {
                if (!parseStudentLine(line, rec))
                    continue;
                students.push_back(Student(rec.username, rec.password, rec.fullName));
            }
            file.close();
        }
    }

    User *authenticateUser(string userType, string username, string password)
    {
        if (userType == "1")
        {
            if (adminUser.login(username, password))
                return &adminUser;
        }
        else if (userType == "2")
        {
            loadStudents();
            for (auto &student : students)
                if (student.login(username, password))
                    return &student;
        }
        return nullptr;
    }
};

int main()
{
    AuthenticationManager authManager;
    string userChoice;

    while (true)
    {
        clearScreen();
        cout << "\n=== Online Examination System ===" << endl;
        cout << "1. Admin Login" << endl;
        cout << "2. Student Login" << endl;
        cout << "3. Exit" << endl;
        cout << "Choice: ";
        if (!(cin >> userChoice))
        {
            cout << "\nInput closed. Exiting." << endl;
            break;
        }

        if (userChoice == "3")
        {
            cout << "Thank you for using the system!" << endl;
            break;
        }

        if (userChoice != "1" && userChoice != "2")
        {
            cout << "Invalid choice!" << endl;
            pressEnterToContinue();
            continue;
        }

        string username, password;
        cout << "Username: ";
        if (!(cin >> username))
        {
            cout << "\nInput closed. Exiting." << endl;
            break;
        }
        cout << "Password: ";
        if (!(cin >> password))
        {
            cout << "\nInput closed. Exiting." << endl;
            break;
        }

        User *user = authManager.authenticateUser(userChoice, username, password);

        if (user != nullptr)
        {
            cout << "\nLogin successful. Welcome, " << user->getFullName() << endl;
            pressEnterToContinue();
            user->showMenu();
        }
        else
        {
            cout << "\nInvalid credentials!" << endl;
            pressEnterToContinue();
        }
    }

    return 0;
}
