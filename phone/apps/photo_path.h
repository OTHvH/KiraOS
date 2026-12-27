/* The way to a photo's file, for photos.c and enhance.c: to delete it, or to put
 * another one next to it. */
static void put_name(wchar *p, const char *t)
{
	do
		*p++ = *t;
	while (*t++);
}

/* Adds the way to folder n to p. Returns its end, or 0 when that isn't found */
static wchar *way(wchar *p, uint32_t from, uint32_t n, uint32_t deep)
{
	struct nk_file f;
	uint32_t i, j;
	wchar *q;

	if (from == n)
		return p;
	for (i = 0; deep && i < NAMES && nk->list(&f, from, 0, i); i++) {
		for (q = p, j = 0; j < 8 && f.name[j] != ' '; j++)
			*q++ = f.name[j];
		*q++ = '\\';
		q = way(q, f.cluster, n, deep - 1);
		if (q)
			return q;
	}
	return 0;
}

static int there(const wchar *path)
{
	int h = fs_open(path, FS_READ_ONLY | FS_SHARED);

	if (h > 0)
		fs_close(h);
	return h > 0;
}

/* Gives the place of the name in path, or 0 when the file isn't found there */
static uint32_t path_of(const struct photo *p, wchar *path)
{
	wchar *q;
	char old[13];
	uint32_t i;

	path[0] = CARD_DRIVE;
	path[1] = ':';
	path[2] = '\\';
	q = way(path + 3, 1, p->cluster >> 24 & 127, 2);
	if (!q)
		return 0;
	for (i = 0; i < 8 && p->name[i] != ' '; i++)
		old[i] = p->name[i];
	old[i++] = '.';
	old[i++] = 'J';
	old[i++] = 'P';
	old[i++] = 'G';
	old[i] = 0;
	put_name(q, old);
	return there(path) ? (uint32_t)(q - path) : 0;
}

/* Only after the person said yes, or when a better one took its place. 1 = gone */
static int delete_photo(const struct photo *p)
{
	wchar path[64];
	struct nk_file other;

	/* The file that was read last stays open, until another one is read */
	if (!path_of(p, path) || !nk->find(&other, 0, "APP", 0) || nk->read(&other, s) <= 0)
		return 0;
	return !fs_delete(path) && !there(path);
}
