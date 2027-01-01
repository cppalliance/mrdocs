#define CLIB_VERSION 1

typedef struct clib_handle clib_handle;

clib_handle *clib_open(int flags);

extern int clib_errno;
