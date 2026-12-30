"""Keyframes as the web writes them, `[{"opacity": 0}, {"opacity": 1}]` or `{"opacity": [0, 1]}`, from and to the list that
the C interface has. The steps are those of "process a keyframes argument" in the Web Animations specification
(https://drafts.csswg.org/web-animations-1/#processing-a-keyframes-argument), up to the parsing of easings and values, which
is the engine's.

A property has its name in snake_case, as on a style (`margin_left`), or its CSS name (`margin-left`, `--size`). Two of them
are called `css_offset` and `css_float`, because a keyframe has an `offset` of its own. A key that is no CSS property is
ignored, as on the web, and so is one that no animation changes (`direction`, `animation_delay`).
"""

from collections.abc import Iterable, Mapping
from typing import Any, Callable, Dict, List, Union

from ._css_properties import NAMES, NOT_ANIMATABLE
from ._runtime import number

#: One keyframe: `offset` (0 to 1, or a place in a range of a scroll-driven timeline: `"entry 25%"`), `easing`, `composite` and CSS properties.
Keyframe = Mapping[str, Union[str, float, None]]
#: All keyframes together, with a list of values for each property.
PropertyIndexedKeyframes = Mapping[str, Any]
#: What `effect.get_keyframes()` returns: `computed_offset` is the offset that a keyframe without one of its own got.
ComputedKeyframe = Dict[str, Any]

_OPERATIONS = ("replace", "add", "accumulate", "auto")


def _key_of(css_name: str) -> str:
    """The key of a CSS property in a keyframe."""
    if css_name.startswith("--"):
        return css_name
    if css_name in ("offset", "float"):
        return f"css_{css_name}"
    return css_name.lstrip("-").replace("-", "_")


#: The CSS property of each key, for those that can be animated.
_PROPERTIES = {_key_of(name): name for name in NAMES if name not in NOT_ANIMATABLE}
_PROPERTIES.update({name: name for name in _PROPERTIES.values() if name != "offset"})


def _text(value) -> str:
    return value if isinstance(value, str) else str(value)


def _offset(value) -> Union[float, str, None]:
    return value if value is None or isinstance(value, str) else number(value)


def _list(value, convert: Callable) -> list:
    """A member that takes a value or a list of them, as a list."""
    if isinstance(value, Iterable) and not isinstance(value, (str, Mapping)):
        return [convert(item) for item in value]
    return [convert(value)]


def _animated(keyframe: Mapping) -> list:
    """The CSS properties among the keys as `(name, value)`, in the order the web reads them in."""
    found = []
    for key, value in keyframe.items():
        if not isinstance(key, str):
            raise TypeError(f"a key of a keyframe must be a str, not {type(key).__name__}")
        name = key if key.startswith("--") else _PROPERTIES.get(key)
        if name is not None:
            found.append((name, value))
    return sorted(found, key=lambda item: item[0])


def _from_mapping(keyframe) -> dict:
    """One keyframe of the list form."""
    if keyframe is None:
        return {"properties": []}
    if not isinstance(keyframe, Mapping):
        raise TypeError(f"a keyframe must be a dict, not {type(keyframe).__name__}")
    made: Dict[str, Any] = {"offset": _offset(keyframe.get("offset"))}
    for member in ("composite", "easing"):
        if keyframe.get(member) is not None:
            made[member] = _text(keyframe[member])
    made["properties"] = [{"name": name, "value": _text(value)} for name, value in _animated(keyframe)]
    return made


def _from_lists(lists: Mapping, check_easing: Callable[[str], None]) -> list:
    """The keyframes of the form that has a list of values for each property."""
    composites = _list(lists["composite"], _text) if lists.get("composite") is not None else []
    easings = _list(lists["easing"], _text) if lists.get("easing") is not None else []
    offsets = _list(lists["offset"], _offset) if lists.get("offset") is not None else []

    # The values of a property are spaced evenly. What falls on the same place is one keyframe.
    places: Dict[float, dict] = {}
    for name, given in _animated(lists):
        values = _list(given, _text)
        for i, value in enumerate(values):
            place = 1.0 if len(values) == 1 else i / (len(values) - 1)
            places.setdefault(place, {"offset": None, "properties": []})["properties"].append({"name": name, "value": value})
    made = [places[place] for place in sorted(places)]

    for i, keyframe in enumerate(made):
        if i < len(offsets):
            keyframe["offset"] = offsets[i]
        if easings:
            keyframe["easing"] = easings[i % len(easings)]
        if composites:
            keyframe["composite"] = composites[i % len(composites)]
    # An easing or an operation without a keyframe must still be a valid one.
    for easing in easings[len(made):]:
        check_easing(easing)
    for operation in composites[len(made):]:
        if operation not in _OPERATIONS:
            raise TypeError(f"{operation!r} is not a CompositeOperationOrAuto: use one of {', '.join(_OPERATIONS)}")
    return made


def keyframes_arg(keyframes, check_easing: Callable[[str], None]) -> List[dict]:
    """The list of `Keyframe` dictionaries of the C interface. `check_easing` raises the web's TypeError for a text that is
    not an easing."""
    if keyframes is None:
        return []
    if isinstance(keyframes, Mapping):
        return _from_lists(keyframes, check_easing)
    if isinstance(keyframes, str) or not isinstance(keyframes, Iterable):
        raise TypeError(f"keyframes must be a list of dicts or a dict of lists, not {type(keyframes).__name__}")
    return [_from_mapping(keyframe) for keyframe in keyframes]


def keyframes_from(results: List[dict]) -> List[ComputedKeyframe]:
    """The keyframes of `effect.get_keyframes()`: the properties are keys of them."""
    made = []
    for result in results:
        keyframe = {key: result[key] for key in ("offset", "computed_offset", "easing", "composite")}
        keyframe.update({_key_of(item["name"]): item["value"] for item in result["properties"]})
        made.append(keyframe)
    return made
