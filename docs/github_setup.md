# Putting the project on GitHub

Phase 3 asks for "a link to a public or private GitHub repository". These steps take about ten
minutes. Do them once, from one team member's computer; the others join afterwards.

## 1. What you need

- A GitHub account for each team member (github.com, free).
- **Git for Windows** from git-scm.com (accept the default options). Visual Studio 2022 also ships
  with Git, so if `git --version` already works in a terminal, skip this.

Tell Git who you are (once per computer; use the e-mail of your GitHub account):

```powershell
git config --global user.name  "Your Name"
git config --global user.email "you@example.com"
```

## 2. Create the empty repository on GitHub

1. Sign in to github.com, choose **+** (top right) then **New repository**.
2. Repository name: `smart-campus-parking`.
3. Choose **Private** (or Public, if the course allows it). If you choose Public, consider
   removing `docs/course-material/` first: it holds the course's Phase 1 and 2 documents.
4. Leave **Add a README**, **.gitignore** and **licence** all switched off. The project already
   has these files, and an empty repository avoids a conflict on the first push.
5. Choose **Create repository**. Keep the page open: it shows the repository address, which looks
   like `https://github.com/YOUR-USERNAME/smart-campus-parking.git`.

## 3. Upload the project

Unzip the project, open a terminal **inside the project folder** (the folder that contains
`CMakeLists.txt`) and run:

```powershell
git init
git add .
git commit -m "Smart Campus Parking: Phase 3 implementation"
git branch -M main
git remote add origin https://github.com/YOUR-USERNAME/smart-campus-parking.git
git push -u origin main
```

The first push opens a browser window asking you to sign in to GitHub. After it finishes, refresh the
repository page: the files are there and the README is displayed underneath them.

**Check before you push** that `git status` does not list a `data/`, `out/`, `build/` or `.vs/`
folder. They are excluded by `.gitignore`; the database file and build outputs must not be uploaded.

### The same thing from inside Visual Studio 2022

**Git > Create Git Repository...**, sign in to GitHub, type the repository name, choose Private, and
choose **Create and Push**. Visual Studio does steps 2 and 3 in one go.

## 4. Give access to the team and to the examiner

On the repository page: **Settings > Collaborators > Add people**. Add the three other team members,
and, if the repository is private, the instructor or teaching assistant (ask which GitHub username
to invite). Each person must accept the invitation e-mail.

## 5. Check the automatic build

Open the **Actions** tab of the repository. The workflow *Build and test* starts by itself after
every push. It builds the project and runs all 97 tests on Windows (with the Visual Studio compiler)
and on Linux. A green tick means both passed; a red cross means something failed, and choosing the
run shows the log.

This matters because the project was prepared and tested on Linux; the first run of this workflow is
the independent confirmation that it also builds with Visual Studio. If the Windows job fails, copy
the error lines from the log and fix them (or ask for help with those lines) before submitting.

Optional: add the status badge to the top of `README.md`, replacing `YOUR-USERNAME`:

```markdown
![Build and test](https://github.com/YOUR-USERNAME/smart-campus-parking/actions/workflows/build.yml/badge.svg)
```

## 6. How the other three members get the code

```powershell
git clone https://github.com/YOUR-USERNAME/smart-campus-parking.git
```

Then in Visual Studio: **File > Open > Folder...** and choose the cloned folder.

## 7. Working together afterwards

The simple routine that avoids most problems:

```powershell
git pull                       # always first: get the others' changes
# ... edit, build, run the tests ...
git add .
git commit -m "Say what you changed and why"
git push
```

- Pull before you start and before you push.
- Run `scp_tests` before every commit. Do not push if a test fails.
- Small commits with clear messages are better than one large one.
- If two people changed the same lines, Git reports a conflict. Open the file, keep the right
  version between the `<<<<<<<` and `>>>>>>>` markers, delete the markers, then `git add` and
  `git commit`.

## 8. Who owns which part, and how to set it up

The team agreed four areas on 18 December 2026. Each owner studies the files of their area, answers
the follow-up questions about it in the discussion, and repeats its manual test cases. The full table
(files and cases) is section 12 of [discussion_guide.md](discussion_guide.md).

| Area | Owner | Manual cases |
|---|---|---|
| 1. Accounts, vehicles, permits, payments | Mohammed Waleed Mohammed | MT-03, MT-09, MT-10, MT-11, MT-12, MT-24, MT-28 |
| 2. Gate, visitors, parking spaces | Mohamed Ahmed Fathi Qassem | MT-01, MT-02, MT-05, MT-06, MT-13, MT-14, MT-15, MT-17, MT-18, MT-19, MT-27 |
| 3. Violations, admin, finance, reports | Moaz Mostafa Mohamed Ahmed | MT-07, MT-08, MT-16, MT-20, MT-21, MT-22, MT-25 |
| 4. Database, tests, build | Yahya Saleh Ibrahim Mohamed | MT-04, MT-23, MT-26, MT-29, and the automated tests |

**The repository owner does this once:**

1. On the repository page: **Settings > Collaborators > Add people**. Type each member's GitHub
   username (or the e-mail of their GitHub account) and choose **Add**. GitHub e-mails them an
   invitation; they must accept it before they can push.
2. Optional, but it makes the split visible to the examiner: open the **Issues** tab, choose
   **New issue** and make one issue per area, for example *Area 1: repeat MT-03, MT-09, MT-10,
   MT-11, MT-12, MT-24 and add screenshots*. On the right of the issue, under **Assignees**, choose
   the owner (only members who accepted the invitation appear there).

**Each member then does this on their own computer:**

1. Tell Git who you are, with the e-mail of your own GitHub account, so your commits show under
   your name:

   ```powershell
   git config --global user.name  "Your full name"
   git config --global user.email "the-email-of-your-github-account@example.com"
   ```

2. Get the code (section 6) and build it (`README.md`, *Run it on Windows with Visual Studio 2022*).
3. Start the program with `2 - Start with clean demo data.bat` and go through your cases in
   [manual_testing.md](manual_testing.md). Some cases need an earlier one first; the
   *Preconditions* row says which.
4. For each case: save a screenshot in `docs/screenshots/team/` (for example `mt-03-yourname.png`),
   link it on the *Team screenshot* line, and fill in the *Repeated by the team on Windows* row
   (Pass or Fail, your name, the date).
5. Commit and push (section 7). If you made an issue for your area, write `Closes #N` (the issue
   number) in the commit message and GitHub closes it for you.

Because each person edits different cases in `manual_testing.md`, Git can usually merge the four
sets of changes without a conflict, as long as everyone pulls before starting. Do not run
`tools/browser-tests/make_manual_doc.py` once the team has started filling in rows: it rebuilds the
whole file and would remove them.

## 9. A note on the commit history

The examiner can see who committed what. The honest way to show that all four of you worked on the
project is for each of you to make real commits from your own account from now on: for example your
own screenshots and results in `docs/manual_testing.md`, corrections you find while studying the
code, the status badge, or improvements to the pages. The agreed split of the areas to study and own
is in section 8 above.

Do not rewrite history or commit under someone else's name to make the split look different from
what happened.

## 10. What to submit

- The repository link.
- If the course also wants a file: on the repository page choose **Code > Download ZIP**, or use the
  zip you already have.
- Make sure the instructor has access if the repository is private.
