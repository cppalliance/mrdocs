mrdocs.register_transform("merge-factories", function(ctx)
    local lib = ctx.corpus.globalNamespace
    local factories, kept, paragraphs = {}, {}, {}
    for _, id in ipairs(lib.members.functions) do
        local f = ctx.corpus.get(id)
        if f.name:sub(1, 5) == "make_" then
            factories[#factories + 1] = f
            paragraphs[#paragraphs + 1] = {
                kind = "paragraph",
                children = f.name .. ": " .. f.doc.brief.children[1].literal
            }
        else
            kept[#kept + 1] = id
        end
    end
    if #factories == 0 then return end

    local shape = {
        kind = "function",
        id = factories[1].id,
        name = "make_shape",
        anchor = "make_shape",
        parent = lib.id,
        extraction = "regular",
        loc = { loc = { { shortPath = factories[1].loc.loc[1].shortPath } } },
        doc = { brief = "Make one of the shapes.", document = paragraphs }
    }

    for _, f in ipairs(factories) do ctx.corpus.delete(f) end
    ctx.corpus.add(shape)
    kept[#kept + 1] = shape.id
    lib.members.functions = kept
end)
