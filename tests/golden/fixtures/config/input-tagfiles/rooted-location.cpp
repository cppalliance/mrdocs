namespace other {

/** A type of the project.
*/
struct mine
{
};

/** Takes the type of the project.

    It refers to @ref other::mine and to @ref other::socket.

    @throws other::socket_error When @ref other::socket::close fails.
*/
void use(mine);

} // namespace other
