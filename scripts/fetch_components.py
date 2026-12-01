import subprocess
import sys
from pathlib import Path

Import("env")

project = Path(env.subst("$PROJECT_DIR"))
subprocess.run([sys.executable, str(project / "fetch_repos.py")], cwd=project, check=True)
