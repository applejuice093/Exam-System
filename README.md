# Online Examination System (C++)

A console app for running multiple-choice exams. An admin builds a question bank,
sets exam papers and assigns them to students; students log in, take timed exams
and see their marks. All data is stored in plain text files next to the program.

## Features

**Admin**
- Add multiple-choice questions (options A-D)
- View the question bank
- Set an exam paper from chosen question IDs
- Assign exams to students
- View students' marks
- Add, remove and list student accounts

**Student**
- Take an assigned exam (time limit of one minute per question, with the time
  left and question number shown before each question)
- View marks and pending exams

## Build and run

You need a C++17 compiler (g++ or clang++).

```bash
make              # builds ./exam_system
make help         # lists build and test targets
./exam_system
```

Want sample questions to play with? `make demo` copies the files in
`examples/` into a separate `demo-data/` folder and starts the app there, so
your real data files are untouched.

Without make: `g++ -std=c++17 -O2 -o exam_system main.cpp`.
On Windows (MinGW or Code::Blocks) the same source builds `exam_system.exe`.

## Default login

The built-in admin account is username `admin`, password `admin123`.
Create student accounts from **Admin > Manage Students**.

To use a different admin password without editing the code, set the
`EXAM_ADMIN_PASSWORD` environment variable before starting the app:

```bash
EXAM_ADMIN_PASSWORD='choose-something-better' ./exam_system
```

(On Windows: `set EXAM_ADMIN_PASSWORD=...` in cmd, or `$env:EXAM_ADMIN_PASSWORD="..."`
in PowerShell.) When it is set, `admin123` no longer works.

## Data files

Created in the working folder as you use the app:

| File | Contents |
| --- | --- |
| `questions.txt` | Question bank |
| `exams.txt` | `examName\|numQuestions\|id1,id2,...` |
| `assignments.txt` | `student\|examName`, one line per assignment |
| `students.txt` | `username obfuscatedPassword Full Name` |
| `marks.txt` | `student\|examName\|score` |

Passwords are only XOR-obfuscated, not securely hashed.

Older builds wrote `marks.txt` as `student exam score` (space-separated), which
broke for exam names with spaces. Those lines are still read; new results use
the `|` format. Exam names and usernames can't contain `|`.

## Rules the app enforces

- An exam is scored against the questions that still exist in the bank, and an
  answer typed after the time limit is not counted.
- Answers must be A-D; anything else re-prompts. Answer letters in
  `questions.txt` are read case-insensitively, so a hand-edited `b` still
  matches a student's `B`.
- Exam names must be unique; assigning the same exam twice to a student is refused,
  including when `assignments.txt` was saved with Windows (CRLF) line endings.
- Removing a student also removes their pending assignments (marks are kept).
  Student and assignment files are rewritten through a temporary file so a
  crash mid-save is less likely to leave a half-written roster.
- Usernames must be 1-32 characters with no spaces or `|`, and cannot be
  `admin` (the built-in administrator login, any capitalization).
- Passwords must be 3-64 characters. Ones that the XOR step would turn into
  whitespace (such as ones with an apostrophe) are also rejected because they
  can't be stored in `students.txt`. Full names can be up to 80 characters.
- An exam that appears more than once in `assignments.txt` for the same
  student is listed (and can be taken) only once.
- The question bank is re-read every time the admin logs in, and saved through
  a temporary file like the other data files.
- Question-bank rows with a missing field, a non-positive or duplicate ID, or
  an answer other than A-D are skipped when the bank is loaded.

## Code layout

| File | Purpose |
| --- | --- |
| `main.cpp` | Menus, file I/O and the `Admin` / `Student` / `AuthenticationManager` classes |
| `exam_utils.h` | Pure helpers (parsing, validation, password obfuscation, time formatting) shared with the tests |
| `examples/` | Sample `questions.txt` and `exams.txt` used by `make demo` |
| `tests/` | Unit tests for `exam_utils.h` and the end-to-end smoke test |

## Tests

```bash
make test        # unit tests, then the end-to-end smoke test
make unit        # unit tests only
```

- `tests/unit_tests.cpp` checks the helpers in `exam_utils.h` (no framework needed),
  including file-line parsers, username rules and password limits.
- `tests/smoke_test.sh` drives the real menus through stdin in a temporary folder:
  admin login, adding questions, setting and assigning an exam, a student taking
  it, account-rule rejections, removing a student, and scoring a lowercase
  answer from a CRLF assignment file. It also checks duplicate assignment
  lines, the countdown text, the `EXAM_ADMIN_PASSWORD` override and a clean
  exit when input ends at the login prompt.

The screen is only cleared when output goes to a terminal, so piping the app's
output to a file (as the smoke test does) gives a clean log.

Without make:

```bash
g++ -std=c++17 -o tests/unit_tests tests/unit_tests.cpp && ./tests/unit_tests
g++ -std=c++17 -o exam_system main.cpp && ./tests/smoke_test.sh
```
