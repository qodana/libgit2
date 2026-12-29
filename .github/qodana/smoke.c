/*
 * Linked against the static archive the qodana-static-libs workflow builds, with the libraries a
 * consumer must add, and run in the workflow's own checkout: proves the archive links on its
 * target, reports the version its headers name, has no network transport compiled in, reads a
 * packed SHA-1 commit (zlib) and a SHA-256 commit as git does, and exports chatter's ignore
 * verdict, judged against .gitignore in both repositories (symlinked .gitignore skipped).
 *
 * Usage: smoke <repository> <sha of HEAD> <a SHA-256 repository> <sha256 of its HEAD>
 */
/* Linked against the static archive: without GIT_STATIC, common.h marks symbols dllimport on Windows. */
#define GIT_STATIC 1
#include <git2.h>
#include <stdio.h>
#include <string.h>
#ifndef _WIN32
#include <sys/stat.h>
#include <unistd.h>
#endif

/* Carried in ignore.c and declared in no public header, as chatter's JNI code declares it. */
extern int chatter_ignore_path_is_ignored(int *ignored, git_repository *repo, const char *pathname);

static int fail(const char *what)
{
	const git_error *e = git_error_last();
	fprintf(stderr, "smoke: %s: %s\n", what, e && e->message ? e->message : "no error message");
	return 1;
}

int main(int argc, char **argv)
{
	int major, minor, rev, features, ignored;
	git_repository *repo = NULL, *sha256 = NULL;
	git_commit *commit = NULL, *sha256_commit = NULL;
	git_oid head;
	char sha[GIT_OID_MAX_HEXSIZE + 1];

	if (argc != 5) {
		fprintf(stderr, "usage: smoke <repository> <sha of HEAD> <a SHA-256 repository> <sha256 of its HEAD>\n");
		return 2;
	}
	if (git_libgit2_init() < 0)
		return fail("init");

	git_libgit2_version(&major, &minor, &rev);
	printf("libgit2 %d.%d.%d\n", major, minor, rev);
	if (major != LIBGIT2_VERSION_MAJOR || minor != LIBGIT2_VERSION_MINOR || rev != LIBGIT2_VERSION_REVISION) {
		fprintf(stderr, "smoke: the archive is %d.%d.%d, its headers %s\n", major, minor, rev, LIBGIT2_VERSION);
		return 1;
	}
	features = git_libgit2_features();
	if (features & (GIT_FEATURE_HTTPS | GIT_FEATURE_SSH)) {
		fprintf(stderr, "smoke: a network transport is compiled in (features %d)\n", features);
		return 1;
	}

	if (git_repository_open(&repo, argv[1]) < 0)
		return fail("open");
	if (git_repository_oid_type(repo) != GIT_OID_SHA1) {
		fprintf(stderr, "smoke: expected SHA-1 oid type on checkout\n");
		return 1;
	}
	if (git_reference_name_to_id(&head, repo, "HEAD") < 0)
		return fail("HEAD");
	git_oid_tostr(sha, sizeof(sha), &head);
	if (strcmp(sha, argv[2]) != 0) {
		fprintf(stderr, "smoke: HEAD is %s, git says %s\n", sha, argv[2]);
		return 1;
	}
	if (git_commit_lookup(&commit, repo, &head) < 0)
		return fail("commit");
	printf("HEAD %s %s\n", sha, git_commit_summary(commit));

	if (chatter_ignore_path_is_ignored(&ignored, repo, "build/smoke") < 0)
		return fail("ignore verdict of build/smoke");
	if (!ignored) {
		fprintf(stderr, "smoke: build/smoke is not ignored, .gitignore has /build/\n");
		return 1;
	}
	if (chatter_ignore_path_is_ignored(&ignored, repo, "src/libgit2/ignore.c") < 0)
		return fail("ignore verdict of src/libgit2/ignore.c");
	if (ignored) {
		fprintf(stderr, "smoke: src/libgit2/ignore.c is ignored\n");
		return 1;
	}
	printf("ignore verdicts as git's\n");

	if (git_repository_open(&sha256, argv[3]) < 0)
		return fail("open SHA-256 repository");
	if (git_repository_oid_type(sha256) != GIT_OID_SHA256) {
		fprintf(stderr, "smoke: expected SHA-256 oid type\n");
		return 1;
	}
	if (git_reference_name_to_id(&head, sha256, "HEAD") < 0)
		return fail("SHA-256 HEAD");
	git_oid_tostr(sha, sizeof(sha), &head);
	if (strlen(sha) != GIT_OID_SHA256_HEXSIZE || strcmp(sha, argv[4]) != 0) {
		fprintf(stderr, "smoke: SHA-256 HEAD is %s, git says %s\n", sha, argv[4]);
		return 1;
	}
	if (git_commit_lookup(&sha256_commit, sha256, &head) < 0)
		return fail("SHA-256 commit");
	if (chatter_ignore_path_is_ignored(&ignored, sha256, "ignored.tmp") < 0 || !ignored) {
		fprintf(stderr, "smoke: SHA-256 ignore verdict failed\n");
		return 1;
	}
#ifndef _WIN32
	{
		char sym_rules[1024], sub_dir[1024], sym_gitignore[1024];
		FILE *f;
		snprintf(sym_rules, sizeof(sym_rules), "%s/sym-rules", argv[3]);
		snprintf(sub_dir, sizeof(sub_dir), "%s/sub", argv[3]);
		snprintf(sym_gitignore, sizeof(sym_gitignore), "%s/sub/.gitignore", argv[3]);
		f = fopen(sym_rules, "w");
		if (!f || fprintf(f, "*.sym\n") < 0 || fclose(f) != 0)
			return fail("write sym-rules");
		if (mkdir(sub_dir, 0755) != 0 || symlink("../sym-rules", sym_gitignore) != 0)
			return fail("symlink sub/.gitignore");
		if (chatter_ignore_path_is_ignored(&ignored, sha256, "sub/a.sym") < 0 || ignored) {
			fprintf(stderr, "smoke: symlinked sub/.gitignore was read instead of skipped\n");
			return 1;
		}
		if (chatter_ignore_path_is_ignored(&ignored, sha256, "sub/a.tmp") < 0 || !ignored) {
			fprintf(stderr, "smoke: root .gitignore stopped applying below symlinked sub/.gitignore\n");
			return 1;
		}
	}
#endif
	printf("SHA-256 HEAD %s %s\n", sha, git_commit_summary(sha256_commit));

	git_commit_free(sha256_commit);
	git_repository_free(sha256);
	git_commit_free(commit);
	git_repository_free(repo);
	git_libgit2_shutdown();
	return 0;
}
