---
interface: SVGPathElement
engine: none
---

# SVGPathElement

A `<path>`: a line of any form.

## getPathData

The commands of the path, each with its letter and its numbers.

They are as the `d` attribute has them. With `normalize` set there are only `M`, `L`, `C` and `Z`: other curves and
arcs become `C`, and the numbers count from the corner of the drawing. If the attribute has a mistake, you get what
comes before it.

Returns: the commands, in order.

## setPathData

Writes the path from commands.

An unknown letter, or a command with too few or too many numbers, ends the path there. An empty path removes the `d`
attribute.

```python
path.set_path_data([{"type": "M", "values": [0, 0]}, {"type": "L", "values": [10, 5]}])
```

```ts
path.setPathData([{ type: "M", values: [0, 0] }, { type: "L", values: [10, 5] }]);
```

```rust
let start = SvgPathSegment { type_: "M".into(), values: Some(vec![0.0, 0.0]) };
let line = SvgPathSegment { type_: "L".into(), values: Some(vec![10.0, 5.0]) };
path.set_path_data(&[start, line])?;
```

```cpp
void draw_line(margen::SVGPathElement& path)
{
    std::vector<margen::SVGPathSegment> line = { { "M", { { 0, 0 } } }, { "L", { { 10, 5 } } } };
    path.set_path_data(line);
}
```

```c
static margen_status example(margen_svg_path_element* path)
{
    static const double start[] = { 0, 0 }, end[] = { 10, 5 };
    margen_svg_path_segment line[2];
    margen_svg_path_segment_default(&line[0]);
    line[0].type = margen_str_from_cstr("M");
    line[0].values = (margen_f64_slice){ start, 2 };
    margen_svg_path_segment_default(&line[1]);
    line[1].type = margen_str_from_cstr("L");
    line[1].values = (margen_f64_slice){ end, 2 };
    return margen_svg_path_element_set_path_data(path, (margen_svg_path_segment_slice){ line, 2 });
}
```

## getPathSegmentAtLength

The command that draws the point at a distance from the start of the path.

Returns: the command, or null for an empty path.

```python
command = path.get_path_segment_at_length(20)
if command:
    letter = command["type"]
```

```ts
const command = path.getPathSegmentAtLength(20);
const letter = command?.type;
```

```rust
if let Some(command) = path.get_path_segment_at_length(20.0)? {
    println!("{} {:?}", command.type_, command.values);
}
```

```cpp
std::string letter_at(margen::SVGPathElement& path, float distance)
{
    std::optional<margen::SVGPathSegment> command = path.get_path_segment_at_length(distance);
    return command ? command->type : "";
}
```

```c
static margen_status example(margen_svg_path_element* path)
{
    margen_svg_path_segment_result command = { 0 };
    margen_status status = margen_svg_path_element_get_path_segment_at_length(path, 20, &command);
    if (status == MARGEN_OK && command.type.data)
        printf("%.*s\n", (int)command.type.len, command.type.data);
    margen_svg_path_segment_result_clear(&command);
    return status;
}
```
