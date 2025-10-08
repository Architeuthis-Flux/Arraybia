# Axis Mapping Quick Reference

## 🎯 Quick Diagnosis

| What You See | What's Wrong | Quick Fix |
|--------------|--------------|-----------|
| Tilt left → particles go up | X/Y swapped | `preset swap_xy` |
| Tilt left → particles go right | X inverted | `preset flip_x` |
| Tilt forward → particles go down | Y inverted | `preset flip_y` |
| Tilt left → particles go down | Both wrong | `preset swap_xy` then `preset flip_x` |

## 📝 Commands Cheat Sheet

```bash
# Show current configuration
show

# Quick presets
preset identity      # Reset to X→X, Y→Y, Z→Z
preset swap_xy       # Rotate 90° (swap X and Y)
preset flip_x        # Mirror left/right
preset flip_y        # Mirror up/down

# Manual mapping: map <sensor> <display> <source> <sign>
map accel x Y -1     # Display X = -Sensor Y
map accel y X +1     # Display Y = +Sensor X
map mag x X -1       # Mag display X = -Mag sensor X
```

## 🧭 Common Orientations

### Sensor Rotated 90° CW
```bash
map accel x Y +1
map accel y X -1
map mag x Y +1
map mag y X -1
```

### Sensor Rotated 90° CCW
```bash
map accel x Y -1
map accel y X +1
map mag x Y -1
map mag y X +1
```

### Sensor Rotated 180°
```bash
preset flip_x
preset flip_y
```

### Sensor Upside Down
```bash
preset flip_x
preset flip_y
map accel z Z -1
map mag z Z -1
```

## 🔬 Testing Procedure

1. **Reset:** `preset identity`
2. **Tilt left:** Particles should move LEFT
3. **Tilt right:** Particles should move RIGHT  
4. **Tilt forward:** Particles should move UP
5. **Tilt back:** Particles should move DOWN

If any direction is wrong, apply corrections above.

## 💡 Pro Tips

- Always start with `preset identity` when testing
- Use `show` to see current mapping before making changes
- Presets are faster than manual `map` commands
- Settings reset on power cycle (not saved to EEPROM)
- Accelerometer and magnetometer have independent mappings

## 🎓 Mapping Syntax

```
map <sensor> <display> <source> <sign>
     ▲         ▲         ▲       ▲
     │         │         │       └─ +1 or -1
     │         │         └───────── X, Y, or Z (sensor axis)
     │         └─────────────────── x, y, or z (display axis)
     └───────────────────────────── accel or mag
```

**Example:** `map accel x Y -1`
- **accel**: Configure accelerometer
- **x**: Affects display X axis (left/right on LED matrix)
- **Y**: Read from sensor Y axis
- **-1**: Invert the value

**Result:** Display X = -Sensor Y

## 🚨 Troubleshooting

| Problem | Check This |
|---------|------------|
| No motion | Run `show`, verify not mapped to AXIS_NONE |
| Erratic motion | Check sensitivity (`set ax_scale 0.15`) |
| Partial motion | One axis might be mapped wrong |
| Unexpected diagonal | Cross-axis contamination, check Z mapping |

## 📊 Default Configuration

```
Accelerometer:
  Display X = +Sensor X
  Display Y = +Sensor Y
  Display Z = +Sensor Z

Magnetometer:
  Display X = +Sensor X
  Display Y = +Sensor Y
  Display Z = +Sensor Z
```

This assumes sensor is mounted aligned with the display.



