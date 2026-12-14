# Sample data

A small question bank and one exam you can use to try the app without typing
questions in first.

```bash
make demo        # copies these files into ./demo-data and starts the app there
```

Or copy them by hand into the folder you run `exam_system` from:

```bash
cp examples/questions.txt examples/exams.txt .
```

Then log in as admin, add a student under **Manage Students**, and assign
"Sample Quiz" to them. The files use the same formats described in the main
README.
