// SPDX-FileCopyrightText: 2026 JigSawFr
// SPDX-License-Identifier: Apache-2.0

#pragma once

#include <aurore/core/view.hpp>

#include <functional>
#include <set>
#include <string>
#include <unordered_map>

// An enum attribute: a string attribute with a table string -> enum (built
// once), for a CommonAttributes named `reg` and a view named `self`. Same formatting as AURORE_REGISTER_ENUM_XML_ATTRIBUTE, for clang-format.
#define AURORE_COMMON_ENUM_XML_ATTRIBUTE(name, enumType, method, ...) \
    reg.registerStringXMLAttribute(name, [](View* self, std::string value) {            \
        static const std::unordered_map<std::string, enumType> enumMap = __VA_ARGS__;    \
        auto found = enumMap.find(value);                                                \
        if (found != enumMap.end())                                                      \
            method(found->second);                                                       \
        else                                                                             \
            aurore::View::fatalXML("Illegal value \"" + value + "\" for XML attribute \"" + name + "\"; expected " + aurore::View::listXMLValues(enumMap)); })

namespace aurore
{

/// The XML attributes that every view of a class has, built once for the
/// process: a handler takes the view it applies to. View::commonAttributes() is
/// every view's; Box and Label, which a screen has by the hundreds, start from
/// a copy of it and add their own (View::shareAttributes()). A view keeps in its
/// own tables only the attributes its class registers on itself
/// (View::registerXMLAttribute and friends).
struct View::CommonAttributes
{
    std::unordered_map<std::string, std::function<void(View*)>> autoAttributes;
    std::unordered_map<std::string, std::function<void(View*, float)>> percentageAttributes;
    std::unordered_map<std::string, std::function<void(View*, float)>> floatAttributes;
    std::unordered_map<std::string, std::function<void(View*, std::string)>> stringAttributes;
    std::unordered_map<std::string, std::function<void(View*, NVGcolor)>> colorAttributes;
    std::unordered_map<std::string, std::function<void(View*, bool)>> boolAttributes;
    std::unordered_map<std::string, std::function<void(View*, std::string)>> filePathAttributes;
    std::set<std::string> knownAttributes;

    void registerAutoXMLAttribute(const std::string& name, std::function<void(View*)> handler)
    {
        autoAttributes[name] = std::move(handler);
        knownAttributes.insert(name);
    }
    void registerPercentageXMLAttribute(const std::string& name, std::function<void(View*, float)> handler)
    {
        percentageAttributes[name] = std::move(handler);
        knownAttributes.insert(name);
    }
    void registerFloatXMLAttribute(const std::string& name, std::function<void(View*, float)> handler)
    {
        floatAttributes[name] = std::move(handler);
        knownAttributes.insert(name);
    }
    void registerStringXMLAttribute(const std::string& name, std::function<void(View*, std::string)> handler)
    {
        stringAttributes[name] = std::move(handler);
        knownAttributes.insert(name);
    }
    void registerColorXMLAttribute(const std::string& name, std::function<void(View*, NVGcolor)> handler)
    {
        colorAttributes[name] = std::move(handler);
        knownAttributes.insert(name);
    }
    void registerBoolXMLAttribute(const std::string& name, std::function<void(View*, bool)> handler)
    {
        boolAttributes[name] = std::move(handler);
        knownAttributes.insert(name);
    }
    void registerFilePathXMLAttribute(const std::string& name, std::function<void(View*, std::string)> handler)
    {
        filePathAttributes[name] = std::move(handler);
        knownAttributes.insert(name);
    }
};

} // namespace aurore
