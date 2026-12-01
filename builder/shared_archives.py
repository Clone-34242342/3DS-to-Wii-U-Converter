"""Import locally extracted 3DS system archives into a shared content store."""
import argparse
import hashlib
import json
import os
import shutil
from pathlib import Path
import tempfile

from dumps import ESSENTIAL_ARCHIVES, SYSTEM_ARCHIVES, is_romfs


def digest_file(path):
    with path.open('rb') as stream:
        return hashlib.file_digest(stream, 'sha256').hexdigest()


def publish_file(path, write, digest):
    """Publish only complete files. Repeated imports reuse verified files."""
    if path.exists():
        if digest_file(path) != digest:
            raise ValueError(f'Existing shared file is corrupt: {path.name}')
        return
    fd, temporary = tempfile.mkstemp(prefix='.import-', dir=path.parent)
    try:
        with os.fdopen(fd, 'wb') as stream:
            write(stream)
            stream.flush()
            os.fsync(stream.fileno())
        if digest_file(Path(temporary)) != digest:
            raise ValueError(f'Source changed during import: {path.name}')
        os.replace(temporary, path)
    finally:
        Path(temporary).unlink(missing_ok=True)


def import_archives(source, store):
    """Return the immutable manifest for one verified set of archives."""
    paths = {}
    for title_id in SYSTEM_ARCHIVES:
        path = source / f'{title_id}.romfs'
        if path.is_file():
            if not is_romfs(path):
                raise ValueError(f'{path.name} is not an extracted RomFS image')
            paths[title_id] = path
    missing = set(ESSENTIAL_ARCHIVES) - paths.keys()
    if missing:
        raise ValueError('Missing essential 3DS system archives: ' + ', '.join(sorted(missing)))
    hashes = {title_id: digest_file(path) for title_id, path in paths.items()}
    manifest = {'format': 1, 'archives': hashes}
    payload = (json.dumps(manifest, sort_keys=True, separators=(',', ':')) + '\n').encode('ascii')
    generation = hashlib.sha256(payload).hexdigest()
    blobs, sets = store / 'blobs', store / 'sets'
    for folder in (blobs, sets):
        folder.mkdir(parents=True, exist_ok=True)
    for title_id, source_path in paths.items():
        checksum = hashes[title_id]
        def copy(stream):
            with source_path.open('rb') as original:
                shutil.copyfileobj(original, stream)
        publish_file(blobs / f'{checksum}.romfs', copy, checksum)
    result = sets / f'{generation}.json'
    publish_file(result, lambda stream: stream.write(payload), generation)
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('source', type=Path, help='folder of extracted title-ID .romfs files')
    parser.add_argument('store', type=Path, help='shared system-archive storage folder')
    args = parser.parse_args()
    try:
        print(import_archives(args.source, args.store))
    except (OSError, ValueError) as error:
        parser.exit(1, f'{error}\n')


if __name__ == '__main__':
    main()
