"""Audit and optionally export an allowlisted local snapshot. Never publishes or flashes."""
import argparse
import hashlib
import json
from pathlib import Path
import re
import shutil

TEXT_SUFFIXES = {".py", ".cpp", ".h", ".hpp", ".c", ".js", ".mjs", ".cjs", ".json", ".yaml", ".yml", ".md", ".txt", ".svg", ".html", ".css"}
PRIVATE_PARTS = {".git", ".venv", ".esphome", "__pycache__", "node_modules", ".pytest_cache", "build", "research"}
PRIVATE_SUFFIXES = {".log", ".pyc", ".pyo", ".bin", ".elf", ".map", ".zip", ".pem", ".key", ".habbit-theme"}
RULES = {
    "github_token": re.compile(r"\b(?:gh[pousr]_[A-Za-z0-9]{20,}|github_pat_[A-Za-z0-9_]{20,})\b"),
    "private_key": re.compile(r"-----BEGIN (?:RSA |EC |OPENSSH )?PRIVATE KEY-----"),
    "user_directory": re.compile(r"[A-Za-z]:[/\\]Users[/\\]|/(?:home|Users)/[^/\s]+/"),
    "private_lan_address": re.compile(r"\b192\.168\.(?!4\.1\b)\d{1,3}\.\d{1,3}\b"),
}


def private_path(relative):
    path = Path(relative)
    return (any(part in PRIVATE_PARTS or part.endswith('.local') for part in path.parts)
            or path.suffix.lower() in PRIVATE_SUFFIXES
            or path.name == 'secrets.yaml' or path.name.startswith('.env')
            or path.name.endswith('-local.yaml'))


def selected_files(root):
    root = root.resolve()
    policy = json.loads((root / '.public-repository.json').read_text(encoding='utf-8'))
    selected, issues = {}, []

    def add(path, required=False):
        # Reject symlinks even when their target would be inside this checkout.
        relative = path.relative_to(root).as_posix()
        if path.is_symlink():
            issues.append({'file': relative, 'rule': 'symlink_not_exported'})
            return
        if private_path(relative) or relative in policy['excluded_files']:
            return
        if not path.is_file():
            if required:
                issues.append({'file': relative, 'rule': 'required_file_missing'})
            return
        selected[relative] = path

    for relative in policy['files'] + policy['trees']:
        if Path(relative).is_absolute() or '..' in Path(relative).parts:
            raise ValueError('Unsafe path in publication policy')
    for relative in policy['files']:
        add(root / relative, required=True)
    for relative in policy['trees']:
        directory = root / relative
        if directory.is_symlink():
            issues.append({'file': relative, 'rule': 'symlink_not_exported'})
            continue
        for path in directory.rglob('*'):
            if path.is_file() or path.is_symlink():
                # Do not export a child reached through a symlinked directory.
                if any(parent.is_symlink() for parent in path.parents if parent != root):
                    issues.append({'file': path.relative_to(root).as_posix(), 'rule': 'symlink_not_exported'})
                    continue
                add(path)
    return dict(sorted(selected.items())), issues


def scan_text(relative, content, private_values=()):
    issues = []
    for line, text in enumerate(content.splitlines(), 1):
        for rule, pattern in RULES.items():
            if pattern.search(text):
                issues.append({'file': relative, 'line': line, 'rule': rule})
        if any(value in text for value in private_values):
            issues.append({'file': relative, 'line': line, 'rule': 'matches_local_secret'})
    return issues


def reference_issues(root, selected):
    """Check relative documentation links, JS modules and required bundled assets."""
    issues = []
    for relative, path in selected.items():
        if path.suffix not in {'.md', '.js', '.css', '.yaml'}:
            continue
        content = path.read_text(encoding='utf-8')
        references = []
        if path.suffix == '.md':
            references += re.findall(r'\]\(([^\s)]+)\)', content)
        elif path.suffix == '.js':
            references += re.findall(r'(?:from\s+|import\s*)[\'"](\.[^\'"]+)[\'"]', content)
        elif path.suffix == '.css':
            references += re.findall(r'url\([\'"]?([^\s\)\'"]+)', content)
        for reference in references:
            if reference.startswith(('#', '/', 'http:', 'https:', 'data:', 'mailto:')):
                continue
            target = (path.parent / reference.split('?')[0].split('#')[0]).resolve()
            if not target.is_relative_to(root):
                issues.append({'file': relative, 'rule': 'reference_outside_repository'})
                continue
            name = target.relative_to(root).as_posix()
            if name not in selected and not any(item.startswith(name.rstrip('/') + '/') for item in selected):
                issues.append({'file': relative, 'rule': 'reference_not_exported', 'target': name})
        if relative == 'firmware/packages/common.yaml':
            for asset in re.findall(r'file:\s*(assets/[^\s]+)', content):
                if asset == 'assets/setup-wifi.png':
                    continue  # Generated from new local credentials, never shipped.
                if 'firmware/' + asset not in selected:
                    issues.append({'file': relative, 'rule': 'firmware_asset_not_exported', 'target': asset})
        if relative == 'custom_components/habbit_desk_pro/frontend/preview.js':
            fonts = re.search(r'const FONT_FILES = \{(.*?)\};', content, re.S)
            for asset in re.findall(r':\s*"([^"]+)"', fonts[1] if fonts else ''):
                name = (path.parent / asset).relative_to(root).as_posix()
                if name not in selected:
                    issues.append({'file': relative, 'rule': 'preview_font_not_exported', 'target': name})
    return issues


def audit(root, *, check_local_secrets=False):
    root = root.resolve()
    selected, issues = selected_files(root)
    private_values = []
    if check_local_secrets and (root / 'firmware/secrets.yaml').is_file():
        import yaml
        data = yaml.safe_load((root / 'firmware/secrets.yaml').read_text(encoding='utf-8'))
        private_values = [value for key, value in data.items()
                          if any(word in key.lower() for word in ('password', 'key', 'token', 'secret'))
                          and isinstance(value, str) and len(value) >= 12]
    inventory = []
    for relative, path in selected.items():
        data = path.read_bytes()
        inventory.append({'path': relative, 'bytes': len(data), 'sha256': hashlib.sha256(data).hexdigest()})
        if path.suffix in TEXT_SUFFIXES or path.name in {'LICENSE', '.gitignore', '.gitattributes', 'CODEOWNERS'}:
            try:
                issues.extend(scan_text(relative, data.decode('utf-8'), private_values))
            except UnicodeDecodeError:
                issues.append({'file': relative, 'rule': 'text_not_utf8'})
    # Every file visible to a plain Git add must be covered by the explicit export policy.
    # Git is optional in the exported snapshot; this check is performed at the source workspace.
    if (root / '.git').exists():
        import subprocess
        result = subprocess.run(['git', 'ls-files', '--cached', '--others', '--exclude-standard', '-z'],
                                cwd=root, capture_output=True, check=True)
        for relative in set(result.stdout.decode('utf-8').split('\0')) - {''}:
            if relative not in selected:
                issues.append({'file': relative, 'rule': 'git_visible_outside_public_policy'})
    issues.extend(reference_issues(root, selected))
    manifest = json.loads((root / 'custom_components/habbit_desk_pro/manifest.json').read_text(encoding='utf-8'))
    for key in ('version', 'documentation', 'issue_tracker', 'codeowners'):
        if not manifest.get(key):
            issues.append({'file': 'custom_components/habbit_desk_pro/manifest.json', 'rule': 'manifest_missing_' + key})
    report = {'files': len(inventory), 'bytes': sum(item['bytes'] for item in inventory),
              'content_checks_passed': not issues, 'issues': issues, 'inventory': inventory,
              'scope': 'allowlist, known secret patterns, optional local-secret comparison; not a full security or license audit'}
    readiness = root / 'publication.json'
    checks = json.loads(readiness.read_text(encoding='utf-8')).get('checks', {}) if readiness.is_file() else {}
    blockers = [name for name, value in checks.items() if value is not True]
    if not checks:
        blockers.append('publication_checks_missing')
    report.update(publication_ready=not issues and not blockers, publication_blockers=blockers)
    return selected, report


def export_snapshot(root, destination, selected):
    root, destination = root.resolve(), destination.resolve()
    # Export into a new staging folder only. Never delete or overwrite a checkout.
    if not destination.is_relative_to(root / 'build') or destination == root / 'build':
        raise ValueError('Output must be a new directory below this checkout/build/')
    if destination.exists():
        raise ValueError('Output already exists; choose a new staging directory')
    destination.mkdir(parents=True)
    for relative, path in selected.items():
        target = destination / relative
        target.parent.mkdir(parents=True, exist_ok=True)
        shutil.copy2(path, target)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--root', type=Path, default=Path(__file__).resolve().parents[1])
    parser.add_argument('--check-local-secrets', action='store_true', help='Compare against local secrets without showing values')
    parser.add_argument('--report', type=Path)
    parser.add_argument('--export', type=Path)
    parser.add_argument('--require-ready', action='store_true', help='Fail while any recorded publication check is pending')
    args = parser.parse_args()
    selected, report = audit(args.root.resolve(), check_local_secrets=args.check_local_secrets)
    if args.report:
        args.report.parent.mkdir(parents=True, exist_ok=True)
        args.report.write_text(json.dumps(report, indent=2, ensure_ascii=False), encoding='utf-8')
    print(json.dumps({key: value for key, value in report.items() if key != 'inventory'}, indent=2, ensure_ascii=False))
    if not report['content_checks_passed']:
        raise SystemExit(1)
    if args.require_ready and not report['publication_ready']:
        raise SystemExit(2)
    if args.export:
        export_snapshot(args.root, args.export, selected)
        print(f'Local snapshot prepared: {args.export}. Nothing published.')


if __name__ == '__main__':
    main()
