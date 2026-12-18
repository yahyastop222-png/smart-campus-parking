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
every push. It builds the project and runs all 70 tests on Windows (with the Visual Studio compiler)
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

## 8. A note on the commit history

The examiner can see who committed what. The honest way to show that all four of you worked on the
project is for each of you to make real commits from your own account from now on: for example your
own screenshots and results in `docs/manual_testing.md`, corrections you find while studying the
code, the status badge, or improvements to the pages. A suggested split of the areas to study and own
is in section 12 of [discussion_guide.md](discussion_guide.md).

Do not rewrite history or commit under someone else's name to make the split look different from
what happened.

## 9. What to submit

- The repository link.
- If the course also wants a file: on the repository page choose **Code > Download ZIP**, or use the
  zip you already have.
- Make sure the instructor has access if the repository is private.
