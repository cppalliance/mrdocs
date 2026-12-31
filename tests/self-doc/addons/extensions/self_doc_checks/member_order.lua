local helpers = require("helpers")

local is_data_member, first_member_function, member_rank, ordered_members,
    order_finding, private_function_finding, record_findings

-- Guard the member order of a record with three rules:
--
-- 1. A non-static data member never comes after a member function, whatever
--    the access of the two. `class C { public: void f(); private: int x_; };`
--    breaks it: a reader learns what the class holds before what it does, and
--    the declaration order of the data members fixes the order the
--    constructor initializes them, so any other order has to fight
--    `-Wreorder`.
-- 2. Within each access section, the member types come first, then the
--    variables, then the functions. `struct S { int x; using T = int; };`
--    breaks it: a reader of one access section finds the types first, because
--    the variables and the functions name them.
-- 3. The private member functions come after the public and protected ones.
--    `class C { void g(); public: void f(); };` breaks it: `g` is a detail of
--    `f`, and a reader looks for what the class offers first.
--
-- A member type is a type alias, a nested class or a nested enumeration. A
-- variable of rule 2 is a data member, static or not, `constexpr` or not. The
-- access section of a member is its `access` field, so a record can open the
-- same access section more than once: rule 2 compares the members of each
-- access with one another, wherever the record declares them. A data member
-- that breaks rules 1 and 2 is reported once, for rule 1.
--
-- The check compares the lines the model records for the members, so it needs
-- the run that extracts private members: a private data member is invisible
-- without it, and a class would look as if it had no data member at all. It
-- covers the records the corpus documents itself, the see-below ones and the
-- ones the configuration marks as implementation-defined, such as the classes
-- in a `detail` namespace. Each violation names the record, the member and the
-- member that comes before it.

--- Whether a symbol is a data member of a record: a variable that belongs to
--- each object rather than to the class, so the constructor initializes it.
--- @param sym table The symbol to check.
--- @return boolean True when the symbol is a non-static data member.
function is_data_member(sym)
    return sym.kind == "variable"
        and sym.storageClass ~= "static"
        and not sym.isConstexpr
        and not sym.isInline
end

--- The group of a member in the order of an access section: 1 for a member
--- type, 2 for a variable, 3 for a function, and nil for anything else, such
--- as a using-declaration or a friend, which the check leaves alone.
--- @param sym table The member to rank.
--- @return number|nil The group, or nil when the member has none.
function member_rank(sym)
    if sym.kind == "typedef" or sym.kind == "record" or sym.kind == "enum" then
        return 1
    end
    if sym.kind == "variable" then
        return 2
    end
    if sym.kind == "function" then
        return 3
    end
    return nil
end

--- The members of a record the check compares, each with its group, its
--- access and its declaration, or its definition when it has no other
--- declaration, leaving out unnamed members, inherited members and members
--- with neither.
--- @param children table Symbols grouped by parent id.
--- @param record table The record to check.
--- @return table The members, each with `sym`, `rank`, `access` and `where`.
function ordered_members(children, record)
    local members = {}
    for _, member in ipairs(children[record.id] or {}) do
        local rank = member_rank(member)
        local where = helpers.declaration(member)
        -- An unnamed member, such as an anonymous union, declares no type a
        -- reader looks up by name, so it takes no group
        if rank and where and member.name and member.name ~= ""
            and not member.inheritedFrom
            and helpers.is_checked(member.extraction) then
            table.insert(members, {
                sym = member,
                rank = rank,
                access = member.access or "none",
                where = where,
            })
        end
    end
    return members
end

--- The first member function a file declares in a record, whatever its access.
--- @param members table The members `ordered_members` returns.
--- @param path string The file, as the `shortPath` of a location.
--- @return table|nil The member, or nil when the file declares none.
function first_member_function(members, path)
    local first = nil
    for _, member in ipairs(members) do
        if member.sym.kind == "function" and member.where.shortPath == path
            and (first == nil
                or member.where.lineNumber < first.where.lineNumber) then
            first = member
        end
    end
    return first
end

local GROUP_NAMES = { "member type", "variable", "member function" }

-- Records rule 2 cannot hold, one reason each. `all_tuple_elements` derives
-- its `value` constant from a call to `check`, a function of the same class,
-- so the function has to come before the variable.
local EXEMPT_RECORDS = {
    ["mrdocs::detail::all_tuple_elements"] = true,
}

--- The message for a member that breaks rule 2: the earliest member of a later
--- group with the same access comes before it. A member of another file says
--- nothing, since the two line numbers would come from different files.
--- @param members table The members `ordered_members` returns.
--- @param here table The member to check, one of them.
--- @return string|nil The message, or nil when the member is in order.
function order_finding(members, here)
    local before = nil
    for _, other in ipairs(members) do
        if other.access == here.access
            and other.rank > here.rank
            and other.where.shortPath == here.where.shortPath
            and other.where.lineNumber < here.where.lineNumber
            and (before == nil or other.where.lineNumber < before.where.lineNumber) then
            before = other
        end
    end
    if not before then
        return nil
    end
    return "is a " .. here.access .. " " .. GROUP_NAMES[here.rank]
        .. " declared after the " .. GROUP_NAMES[before.rank] .. " "
        .. before.sym.name .. "; each access section declares its member"
        .. " types, then its variables, then its functions"
end

--- The message for a private member function that breaks rule 3: a public or
--- protected one of the same file comes after it.
--- @param members table The members `ordered_members` returns.
--- @param here table The member to check, one of them.
--- @return string|nil The message, or nil when the member is in order.
function private_function_finding(members, here)
    if here.sym.kind ~= "function" or here.access ~= "private" then
        return nil
    end
    local after = nil
    for _, other in ipairs(members) do
        if other.sym.kind == "function" and other.access ~= "private"
            and other.where.shortPath == here.where.shortPath
            and other.where.lineNumber > here.where.lineNumber
            and (after == nil or other.where.lineNumber < after.where.lineNumber) then
            after = other
        end
    end
    if not after then
        return nil
    end
    return "is a private member function declared before the "
        .. after.access .. " member function " .. after.sym.name
        .. "; private functions come last"
end

--- The findings for one record: each data member that breaks rule 1, and each
--- other member that breaks rule 2 or 3.
--- @param children table Symbols grouped by parent id.
--- @param record table The record to check.
--- @param qualified string The qualified name of the record.
--- @return table The findings, each with `name` and `message`.
function record_findings(children, record, qualified)
    local findings = {}
    local members = ordered_members(children, record)
    for _, here in ipairs(members) do
        local message = nil
        local func = is_data_member(here.sym)
            and first_member_function(members, here.where.shortPath) or nil
        if func and func.where.lineNumber < here.where.lineNumber then
            message = "is declared after the member function "
                .. func.sym.name .. "; data members come first"
        elseif not EXEMPT_RECORDS[qualified] then
            message = order_finding(members, here)
        end
        message = message or private_function_finding(members, here)
        if message then
            table.insert(findings, { name = here.sym.name, message = message })
        end
    end
    return findings
end

helpers.register_record_check("member-order", record_findings)
