// The entry of a JavaScript extension in a directory of its own. JerryScript
// has no module loader, so the directory holds this one file.

mrdocs.register_transform("rename", function(ctx)
{
    for (var sym of ctx.corpus)
    {
        if (sym.kind === "function")
        {
            sym.name = sym.name + "_from_index";
        }
    }
});
