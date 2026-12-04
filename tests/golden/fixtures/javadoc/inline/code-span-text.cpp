/** Show code spans as written, with no Markdown applied inside.

    Not emphasis: `x *y* z`. Not strong: `x **y** z`. Not a link:
    `[t](u)`. A backslash, kept: `a \* b`. An unmatched bracket, kept
    unmatched: `[pos, pos + len)`. Spaces after brackets, kept:
    `a[ i ] == b[ i ]`. Not emphasis in HTML code: <code>x *y* z</code>.
    Not emphasis in HTML code with markup:
    <code><em>x *y* z</em></code>.
    Not emphasis after the c command: @c *p*
 */
void f();
