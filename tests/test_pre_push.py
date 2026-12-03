"""Exercise the real pre-push hook using temporary repositories and local pushes."""
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest

HOOK = Path(__file__).resolve().parents[1] / '.githooks/pre-push'


class PrePushTests(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory(prefix='aldes-pre-push-')
        self.addCleanup(self.tmp.cleanup)
        self.root = Path(self.tmp.name)
        self.repo = self.root / 'work'
        self.remote = self.root / 'remote.git'
        subprocess.run(['git', 'init', '--bare', str(self.remote)], check=True, capture_output=True)
        subprocess.run(['git', 'init', '-b', 'main', str(self.repo)], check=True, capture_output=True)
        for key, value in (('user.name', 'Hook test'), ('user.email', 'hook@example.invalid'),
                           ('commit.gpgsign', 'false'), ('tag.gpgsign', 'false'),
                           ('core.hooksPath', '.githooks')):
            self.git('config', key, value)
        (self.repo / '.githooks').mkdir()
        shutil.copy2(HOOK, self.repo / '.githooks/pre-push')
        self.git('remote', 'add', 'origin', str(self.remote))

    def git(self, *args, check=True):
        return subprocess.run(['git', *args], cwd=self.repo, text=True,
                              capture_output=True, check=check)

    def commit(self, version=None):
        if version is not None:
            (self.repo / 'VERSION').write_text(version + '\n')
            self.git('add', 'VERSION')
        self.git('commit', '--allow-empty', '-m', 'fixture')
        return self.git('rev-parse', 'HEAD').stdout.strip()

    def remote_refs(self):
        return self.git('ls-remote', 'origin').stdout

    def rejected(self, *refs):
        result = self.git('push', 'origin', *refs, check=False)
        self.assertNotEqual(result.returncode, 0)
        self.assertIn('pre-push: refusing', result.stderr)
        return result.stderr

    def test_branches_and_nonrelease_tags_need_no_version(self):
        self.commit()
        self.git('push', 'origin', 'main')
        self.git('tag', 'research-checkpoint')
        self.git('push', 'origin', 'research-checkpoint')
        self.assertIn('refs/heads/main', self.remote_refs())
        self.assertIn('refs/tags/research-checkpoint', self.remote_refs())

    def test_lightweight_and_annotated_tags_use_their_own_commits(self):
        first = self.commit('0.3.1')
        second = self.commit('0.3.2')
        self.commit('9.9.9')
        (self.repo / 'VERSION').write_text('dirty-worktree-version\n')
        self.git('tag', 'v0.3.1', first)
        self.git('tag', '-a', 'v0.3.2', second, '-m', 'annotated release')
        self.git('push', 'origin', 'v0.3.1', 'v0.3.2')
        refs = self.remote_refs()
        self.assertIn(first + '\trefs/tags/v0.3.1', refs)
        self.assertIn(second + '\trefs/tags/v0.3.2^{}', refs)

    def test_one_mismatched_tag_blocks_the_whole_push(self):
        commit = self.commit('0.3.1')
        self.git('tag', 'v0.3.1')
        self.git('tag', '-a', 'v0.3.2', '-m', 'wrong version')
        error = self.rejected('main', 'v0.3.1', 'v0.3.2')
        self.assertIn('refs/tags/v0.3.2', error)
        self.assertIn(commit, error)
        self.assertIn('expected tag v0.3.1', error)
        self.assertEqual(self.remote_refs(), '')

    def test_destination_tag_and_exact_version_are_checked(self):
        self.commit('0.3.1')
        self.git('tag', 'candidate')
        self.git('push', 'origin', 'candidate:refs/tags/v0.3.1')
        for tag in ('v0.3.10', 'v0.3.1-rc.1'):
            with self.subTest(tag=tag):
                self.assertIn('expected tag v0.3.1',
                              self.rejected('candidate:refs/tags/' + tag))
        self.assertNotIn('refs/tags/v0.3.10', self.remote_refs())

    def test_missing_or_empty_version_is_rejected(self):
        self.commit()
        self.git('tag', 'v0.3.1')
        self.assertIn('VERSION is missing, unreadable or empty', self.rejected('v0.3.1'))
        self.commit('')
        self.git('tag', '-f', 'v0.3.1')
        self.assertIn('VERSION is missing, unreadable or empty', self.rejected('v0.3.1'))
        self.assertEqual(self.remote_refs(), '')

    def test_tag_target_must_be_a_commit(self):
        self.commit('0.3.1')
        blob = self.git('rev-parse', 'HEAD:VERSION').stdout.strip()
        self.git('tag', 'v0.3.1', blob)
        self.assertIn('does not resolve to a commit', self.rejected('v0.3.1'))
        self.assertEqual(self.remote_refs(), '')

    def test_release_tag_deletion_is_allowed(self):
        self.commit('0.3.1')
        self.git('tag', 'v0.3.1')
        self.git('push', 'origin', 'v0.3.1')
        self.commit('9.9.9')
        self.git('push', 'origin', '--delete', 'v0.3.1')
        self.assertNotIn('refs/tags/v0.3.1', self.remote_refs())


if __name__ == '__main__':
    unittest.main(verbosity=2)
