-- tone.lua: the beeper's tone changes in MAME, to TONE_OUT ("MODE SECONDS
-- ATTOSECONDS" a line), with MAME's own tone kept off.
--
-- MAME 0.288's channelf sound (channelf_a.cpp, sound_stream_update) writes
-- its silent samples to output 1 of a stream that has only output 0, past
-- the end of its buffer, and MAME crashes a few seconds after a game first
-- beeps. So a write tap clears the tone bits (6 and 7) of each write to
-- port 5 before the driver sees them, and the tone never starts. The bits
-- also go into port 5's latch, which the BIOS reads back (to change the
-- row and keep the tone), so a read tap puts them back into what the F8
-- reads: the game sees port 5 as it would without the taps, and runs as it
-- would. The write tap logs each change of the tone the game asked for.
local out = assert(io.open(assert(os.getenv("TONE_OUT"), "tone.lua: TONE_OUT"), "w"))
local space = manager.machine.devices[":maincpu"].spaces["io"]
local mode, written = 0, 0
local wtap = space:install_write_tap(5, 5, "cf_tone", function(offset, data, mask)
    written = data
    local m = (data >> 6) & 3
    if m ~= mode then
        mode = m
        local t = manager.machine.time
        out:write(string.format("%d %d %d\n", m, t.seconds, t.attoseconds))
    end
    return data & 0x3f
end)
local rtap = space:install_read_tap(5, 5, "cf_tone_back", function(offset, data, mask)
    return data | (written & 0xc0)
end)
local stop = emu.add_machine_stop_notifier(function() out:close() end)
return { wtap = wtap, rtap = rtap, stop = stop }
