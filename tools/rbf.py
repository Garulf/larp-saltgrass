"""The game's binary layout format (RBF0), written from an element tree.

The tree uses vicerpf's XML form: `<height value="float:12.0"/>` is a number, `<x value="bool:true"/>` a switch,
text inside an element is text, and any other attribute (`type`, `key`) is a string attribute.
"""

import struct
import xml.etree.ElementTree as ET

STRUCT, INT, TRUE, FALSE, FLOAT, VEC3, STRING = range(7)
CLOSE, DATA, VERSION = 0xFFFF, 0xFFFD, 0xFFFB


def is_typed(text):
    return text.partition(":")[0] in ("float", "int", "bool")


class _Writer:
    def __init__(self):
        self.out = bytearray(b"RBF0")
        self.names = {}
        self.u16(VERSION)
        self.u16(1)

    def u16(self, value):
        self.out += struct.pack("<H", value)

    def name(self, kind, name):
        first_use = name not in self.names
        self.u16(self.names.setdefault(name, len(self.names)) | kind << 12)
        if first_use:
            self.text(name)

    def text(self, text):
        encoded = text.encode()
        self.u16(len(encoded))
        self.out += encoded

    def value(self, name, text):
        kind, _, value = text.partition(":")
        if kind == "float":
            self.name(FLOAT, name)
            self.out += struct.pack("<d", float(value))
        elif kind == "int":
            self.name(INT, name)
            self.out += struct.pack("<q", int(value))
        elif kind == "bool":
            self.name(TRUE if value == "true" else FALSE, name)
        else:
            raise ValueError(f"unknown value {text!r} in {name}")

    def attribute(self, name, text):
        if is_typed(text):
            self.value(name, text)
        else:
            self.name(STRING, name)
            self.text(text)

    def element(self, element):
        attributes = element.attrib
        if list(attributes) == ["value"] and not len(element) and is_typed(attributes["value"]):
            self.value(element.tag, attributes["value"])
            return
        self.name(STRUCT, element.tag)
        self.out += struct.pack("<IH", 0, len(attributes))
        for name, text in attributes.items():
            self.attribute(name, text)
        if element.text and not len(element):
            encoded = element.text.encode() + b"\0"
            self.u16(DATA)
            self.out += struct.pack("<I", len(encoded)) + encoded
        for child in element:
            self.element(child)
        self.u16(CLOSE)


def to_bytes(root):
    """The file for ROOT, the element inside vicerpf's `<rbf>`."""
    writer = _Writer()
    writer.element(root)
    return bytes(writer.out)


def from_bytes(data):
    """The element tree of a file, for checks."""
    if data[:4] != b"RBF0":
        raise ValueError("not an RBF0 file")
    at, names, stack, root = 4, [], [], None
    attributes_left = 0

    def take(count):
        nonlocal at
        at += count
        if at > len(data):
            raise ValueError("the file ends early")
        return data[at - count : at]

    def u16():
        return struct.unpack("<H", take(2))[0]

    while at < len(data):
        tag = u16()
        if tag == CLOSE:
            stack.pop()
        elif tag == VERSION:
            take(2)
        elif tag == DATA:
            stack[-1].text = take(struct.unpack("<I", take(4))[0]).rstrip(b"\0").decode()
        else:
            kind, index = tag >> 12, tag & 0xFFF
            if index == len(names):
                names.append(take(u16()).decode())
            name = names[index]
            if kind == STRUCT:
                attributes_left = struct.unpack("<IH", take(6))[1]
                element = ET.Element(name)
                if stack:
                    stack[-1].append(element)
                else:
                    root = element
                stack.append(element)
                continue
            if kind == STRING:
                attributes_left -= 1
                stack[-1].set(name, take(u16()).decode())
                continue
            text = {
                INT: lambda: f"int:{struct.unpack('<q', take(8))[0]}",
                FLOAT: lambda: f"float:{struct.unpack('<d', take(8))[0]}",
                TRUE: lambda: "bool:true",
                FALSE: lambda: "bool:false",
            }[kind]()
            if attributes_left:
                attributes_left -= 1
                stack[-1].set(name, text)
            else:
                ET.SubElement(stack[-1], name, value=text)
    if stack or root is None:
        raise ValueError("the file has an open element at its end")
    return root
