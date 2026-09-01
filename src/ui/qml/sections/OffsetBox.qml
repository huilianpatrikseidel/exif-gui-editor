import QtQuick
import QtQuick.Controls

// A spin box that shows a unit suffix. Qt Quick's SpinBox has no suffix
// property, so the conversion functions supply it.
SpinBox {
    id: box

    property string suffix: ""
    signal valueEdited(int newValue)

    // Without a name every offset box is an anonymous spinner - indistinguishable
    // to a screen reader, and to anything else reading the accessibility tree.
    // Widgets derived one from the buddy label; QML does not.
    property string label: ""
    Accessible.name: box.label

    from: -9999
    to: 9999
    editable: true
    implicitWidth: 110

    textFromValue: (value, locale) => value + box.suffix
    valueFromText: (text, locale) => {
        const parsed = parseInt(text, 10)
        return isNaN(parsed) ? 0 : parsed
    }

    onValueChanged: box.valueEdited(value)
}
