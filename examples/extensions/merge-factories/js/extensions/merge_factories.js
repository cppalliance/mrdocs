mrdocs.register_transform("merge-factories", function(ctx) {
    const lib = ctx.corpus.globalNamespace;
    const factories = lib.members.functions
        .map(ctx.corpus.get)
        .filter((f) => f.name.startsWith("make_"));
    if (factories.length === 0) return;

    const shape = {
        kind: "function",
        id: factories[0].id,
        name: "make_shape",
        anchor: "make_shape",
        parent: lib.id,
        extraction: "regular",
        loc: { loc: [{ shortPath: factories[0].loc.loc[0].shortPath }] },
        doc: {
            brief: "Make one of the shapes.",
            document: factories.map((f) => ({
                kind: "paragraph",
                children: f.name + ": " + f.doc.brief.children[0].literal
            }))
        }
    };

    factories.forEach((f) => ctx.corpus.delete(f));
    ctx.corpus.add(shape);
    lib.members.functions = lib.members.functions.filter(ctx.corpus.has);
});
