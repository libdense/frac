-- Hyprland Softspace Framebuffer & Cavity Window Bridge for Omarchy (`frac`)
-- Loaded optionally from `~/.config/hypr/hyprland.lua` via `dofile(os.getenv("OMARCHY_PATH") .. "/frac/omarchy/hypr-softspace.lua")`

if o and o.window then
  o.window("frac-softspace-fb", {
    float = true,
    pin = false,
    size = "640 400",
    center = true
  })
end

if hl and hl.env then
  hl.env("OMARCHY_SOFTSPACE", "1")
  hl.env("FRAC_BOUNDARY_PROTOCOL", "HTTPC02")
end
