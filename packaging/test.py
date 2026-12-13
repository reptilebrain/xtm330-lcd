"""Check the packed metadata and simulate lifecycle hooks with local service stubs."""
import json
from pathlib import Path
import subprocess
import sys
import tempfile

metadata = json.loads(Path(sys.argv[1]).read_text())
for directory in metadata["paths"]:
    for entry in [directory, *directory.get("files", [])]:
        acl = entry["acl"]
        assert acl["user"] == acl["group"] == "root", entry
        assert acl["mode"] in (0o644, 0o755), entry

with tempfile.TemporaryDirectory() as work:
    root = Path(work)
    for folder in ("etc/init.d", "etc/config", "tmp/sysinfo", "usr/share"):
        (root / folder).mkdir(parents=True)
    service = root / "etc/init.d/xtm330-lcd"
    events = root / "events"
    for script in (service, root / "etc/init.d/rpcd"):
        script.write_text('#!/bin/sh\necho "$1" >> events\n'
                          'if [ "$1" = enabled ]; then test -f enabled; elif [ "$1" = start ] && [ -f fail-start ]; then exit 7; fi\n')
        script.chmod(0o755)
    model = root / "tmp/sysinfo/model"
    model.write_text("WatchGuard XTM 330 (NC5AE7)\n")
    defaults = root / "usr/share/xtm330-lcd/default.config"
    defaults.parent.mkdir()
    defaults.write_text("default")
    def run(hook):
        text = metadata["scripts"][hook]
        for prefix in ("/etc/", "/usr/share/", "/tmp/"):
            text = text.replace(prefix, "." + prefix)
        events.write_text("")
        subprocess.run(["sh", "-c", text], cwd=work, check=True)
        return events.read_text().splitlines()

    assert run("post-install") == ["enable", "start"]
    config = root / "etc/config/xtm330-lcd"
    assert config.read_text() == "default"
    config.write_text("custom")
    (root / "enabled").touch()
    assert run("post-upgrade") == ["enabled", "restart"]
    (root / "enabled").unlink()
    assert run("post-upgrade") == ["enabled"]
    assert run("pre-deinstall") == ["stop", "disable"]
    assert run("post-deinstall") == []
    # Reinstallation must start directly and propagate a failed start.
    (root / "fail-start").touch()
    try:
        run("post-install")
    except subprocess.CalledProcessError as error:
        assert error.returncode == 7
    else:
        raise AssertionError("post-install masked a service start failure")
    (root / "fail-start").unlink()
    assert run("post-install") == ["enable", "start"]
    assert config.read_text() == "custom"
print("Package ownership and simulated lifecycle passed")
