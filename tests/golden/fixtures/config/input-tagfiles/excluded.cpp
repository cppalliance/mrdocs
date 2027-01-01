namespace ext {
struct thing {};
}

/** Take a thing of another library.

    The parameter is an @ref ext::thing, which the tagfile documents and
    this corpus excludes. @ref ext::other is only in the tagfile.
*/
void
f(ext::thing t);
