/*
 * Linked against the static archive the qodana-static-libs workflow builds, with the libraries a
 * consumer must add, and run in the workflow's own checkout: proves the archive links on its
 * target, reports the version its headers name, has no network transport compiled in, and reads
 * a packed commit (zlib) as git does.
 *
 * Usage: smoke <repository> <sha of HEAD as git reports it>
 */
#include <git2.h>
#include <stdio.h>
#include <string.h>

static int fail(const char *what)
{
	const git_error *e = git_error_last();
	fprintf(stderr, "smoke: %s: %s\n", what, e && e->message ? e->message : "no error message");
	return 1;
}

int main(int argc, char **argv)
{
	int major, minor, rev, features;
	git_repository *repo = NULL;
	git_commit *commit = NULL;
	git_oid head;
	char sha[GIT_OID_MAX_HEXSIZE + 1];

	if (argc != 3) {
		fprintf(stderr, "usage: smoke <repository> <sha of HEAD>\n");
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

	git_commit_free(commit);
	git_repository_free(repo);
	git_libgit2_shutdown();
	return 0;
}
