local helpers = require("helpers")

local member_functions, record_findings

-- Guard the overload grouping: the overloads of a function with the same
-- access sit together in the member list of a record, with no other function
-- between them. A private overload sits in the private section, apart from the
-- public overloads.
--
-- A reader who looks up one function then finds every way to call it in one
-- place, and a new overload has an obvious spot to join. The constructors of a
-- record count as one group, since they all carry the name of the record.
--
-- The check compares the lines the model records for the members, so it needs
-- the run that extracts private members: a private overload is invisible
-- without it, and a group could look contiguous while a private function of
-- another name sits inside it. It covers the records the corpus documents
-- itself, the see-below ones and the ones the configuration marks as
-- implementation-defined, such as the classes in a `detail` namespace. Each
-- violation names the record, the overload, the line of the previous overload
-- and the function that separates them.

--- The member functions of a record that the check compares.
--- @param children table Symbols grouped by parent id.
--- @param record table The record to check.
--- @return table The member functions, each with its `name` and `where`
---         location and its `access`, in declaration order.
function member_functions(children, record)
    local functions = {}
    for _, member in ipairs(children[record.id] or {}) do
        local where = helpers.declaration(member)
        if member.kind == "function" and not member.inheritedFrom
            and helpers.is_checked(member.extraction) and where then
            table.insert(functions, {
                name = member.name,
                access = member.access or "none",
                where = where,
            })
        end
    end
    table.sort(functions, function(a, b)
        if a.where.shortPath ~= b.where.shortPath then
            return a.where.shortPath < b.where.shortPath
        end
        return a.where.lineNumber < b.where.lineNumber
    end)
    return functions
end

--- The findings for one record: each overload declared after a function of
--- another name or access that itself comes after an earlier overload of the
--- same name and access. A function of another file says nothing, since the two
--- line numbers would come from different files.
--- @param children table Symbols grouped by parent id.
--- @param record table The record to check.
--- @return table The findings, each with `name` and `message`.
function record_findings(children, record)
    local findings = {}
    local functions = member_functions(children, record)
    local previous = {}
    for index, func in ipairs(functions) do
        local group = func.access .. " " .. func.name
        local before = previous[group]
        if before and before.where.shortPath == func.where.shortPath then
            for between = before.index + 1, index - 1 do
                local other = functions[between]
                if other.name ~= func.name or other.access ~= func.access then
                    table.insert(findings, {
                        name = func.name,
                        message = "overload at line " .. string.format("%d", func.where.lineNumber)
                            .. " is separated from the one at line "
                            .. string.format("%d", before.where.lineNumber)
                            .. " by the " .. other.access .. " " .. other.name,
                    })
                    break
                end
            end
        end
        previous[group] = { index = index, where = func.where }
    end
    return findings
end

helpers.register_record_check("overloads-together", record_findings)
