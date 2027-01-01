struct socket {};

namespace app {

/** Take a socket.

    The parameter is a @ref socket. Inside `app` that name is the `app::socket`
    the tagfile lists, as it would be if both were one project, so it links to
    the tagfile's page. The corpus has only the excluded ::socket, and the
    tagfile lists no such symbol, so @ref ::socket has no link.
*/
void
f(socket s);

} // app
