"""Offline workflow and retry-budget tests. This script never calls GitHub."""
from pathlib import Path
import re
from collections import defaultdict

class TrialLog:
    def __init__(self):
        self.attempts = 0
        self.fixes = defaultdict(int)
        self.results = defaultdict(list)
        self.retries = set()

    def authorize(self, issue, sha, state, hypothesis=""):
        if state in {"awaiting", "cancelled", "approval", "permissions", "config", "failed", "duplicate"}:
            return False
        if self.attempts >= 8:
            return False
        if state == "infra":
            if sha in self.retries:
                return False
            self.retries.add(sha)
        elif state == "fix":
            hist = self.results[issue]
            if not hypothesis or self.fixes[issue] >= 3:
                return False
            if len(hist) >= 3 and (hist[-1] == hist[-3] or hist[-1][1] >= hist[-2][1] >= hist[-3][1]):
                return False
            self.fixes[issue] += 1
        elif state != "initial":
            return False
        self.attempts += 1
        return True

def test_ledger():
    log = TrialLog()
    for state in ("awaiting", "cancelled", "approval", "permissions", "config", "failed", "duplicate"):
        assert not log.authorize("a","sha",state)
    assert log.attempts == 0
    assert log.authorize("a","sha","infra")
    assert not log.authorize("a","sha","infra")
    for i, name in enumerate(("A","B","A")):
        log.results["a"].append((name, 1 if name=="A" else 2))
        assert log.authorize("a",str(i),"fix",name) == (i<2)
    assert log.fixes["a"] == 2
    for i in range(4):
        log.results["b"].append(("x", 9-i))
        assert log.authorize("b",str(i),"fix","improve") == (i<3)
    assert log.authorize("c","new","initial")
    assert log.authorize("d","other","initial")
    assert not log.authorize("e","sha","initial")
    assert log.attempts == 8
    print("T23 simulated retry ledger passed")

def test_actions():
    base = Path(__file__).resolve().parents[1]
    files = list((base/".github/workflows").glob("*.y*ml"))
    assert len(files)==1
    workflow=files[0].read_text(encoding="utf-8")
    assert "contents: read" in workflow and "persist-credentials: false" in workflow
    assert "cancel-in-progress: true" in workflow and "timeout-minutes: 25" in workflow
    assert not re.search(r"\b(?:schedule|workflow_run|repository_dispatch|pull_request_target|write-all):",workflow)
    assert not re.search(r"contents:\s*write|git (?:commit|push|tag)|gh (?:workflow|run|release)|secrets\.",workflow)
    for action in re.findall(r"uses:\s*(\S+)",workflow):
        assert re.fullmatch(r"actions/(?:checkout|upload-artifact)@[0-9a-f]{40}",action)
    def automatic(event, ref):
        if event == "push":
            return ref in ("main", "feature/install-tracker", "feature/observer-03","feature/self-upgrade","fix/explorer-selection")
        if event == "pull_request":
            return "pull_request:" in workflow and ref not in ("feature/install-tracker", "feature/observer-03","feature/self-upgrade","fix/explorer-selection")
        return False
    assert automatic("push","main")
    assert not automatic("push","v1.0.0")
    assert not automatic("cancelled","main")
    assert not automatic("workflow_run","main")
    for ref in ("feature/install-tracker","feature/observer-03","feature/self-upgrade","fix/explorer-selection","another-branch"):
        assert int(automatic("push",ref))+int(automatic("pull_request",ref))<=1
    print("T22 workflow and trigger simulation passed")

if __name__=="__main__":
    test_actions()
    test_ledger()
