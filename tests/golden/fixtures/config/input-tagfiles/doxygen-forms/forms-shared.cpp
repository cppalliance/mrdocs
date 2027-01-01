namespace lib {

/** An overload of ours that the tagfile also documents.

    The symbol is ours, so the reference links to our page and the tagfile
    is not asked: @ref f(int).
*/
void
f(int);

/** An overload of ours that the tagfile does not document.

    The tagfile has an overload set of that name, but none takes these
    parameters. The reference links to our page: @ref f(char,char).
*/
void
f(char, char);

} // lib

/** The name holds our overloads and the tagfile ones. The reference
    links to the set of our corpus, and the page of the tagfile set is
    not used: @ref lib::f.
*/
void
outside();
