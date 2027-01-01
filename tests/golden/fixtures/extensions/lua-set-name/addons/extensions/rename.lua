-- Mutate every function from a Lua extension. Exercises two shapes
-- of direct assignment: a scalar string write (`name`) and a
-- nested-object write whose leaves are `Polymorphic<Inline>` values
-- selected by a kebab-case `kind` tag.
--
-- `pairs(ctx.corpus)` gives a count from 1 and each symbol.

mrdocs.register_transform("set-name", function(ctx)
    for _, sym in pairs(ctx.corpus) do
        if sym.kind == "function" then
            sym.name = "renamed_" .. sym.name
            sym.doc = {
                brief = {
                    children = {
                        { kind = "text",
                          literal = "Brief rewritten by Lua extension" }
                    }
                }
            }
        end
    end
end)
