-- Standard Lua 5.4. Write one report on stdout through the installed SDK driver.
local Report = {}
Report.__index = Report

local function encode(text)
    assert(type(text) == "string" and not text:find("%z"), "invalid UTF-8 field")
    return (text:gsub(".", function(byte)
        return string.format("%02x", byte:byte())
    end))
end

local function append(self, command, ...)
    assert(self.lines, "report already closed")
    local fields = {command}
    for index = 1, select("#", ...) do
        fields[#fields + 1] = encode(select(index, ...))
    end
    self.lines[#self.lines + 1] = table.concat(fields, "\t")
    return self
end

function Report.new(project)
    return append(setmetatable({lines = {}}, Report), "create", project)
end

function Report:context(key, value)
    return append(self, "context", key, value)
end

function Report:campaign(name, revision)
    return append(self, "campaign", name, revision)
end

function Report:result(target, test, outcome, detail)
    return append(self, "result", target, test, outcome, detail or "")
end

function Report:evidence(label, text)
    return append(self, "evidence", label, text)
end

function Report:assert_equal(label, expected, actual)
    return append(self, "assert_equal", label, expected, actual)
end

function Report:assert_true(label, condition)
    assert(type(condition) == "boolean")
    return append(self, "assert_true", label, tostring(condition))
end

function Report:finish()
    append(self, "finish")
    local command = "python3 -m testpipe_native"
    if package.config:sub(1, 1) == "\\" then
        command = "python -m testpipe_native"
    end
    local pipe = assert(io.popen(command, "w"))
    local written, problem = pipe:write(table.concat(self.lines, "\n"), "\n")
    self.lines = nil
    local ok, _, code = pipe:close()
    assert(written, problem)
    assert(ok and code == 0, "TestPipe status " .. tostring(code))
end

return Report
