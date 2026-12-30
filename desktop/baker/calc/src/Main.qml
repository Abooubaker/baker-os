import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

ApplicationWindow {
    id: win
    visible: true
    width: 620; height: 690
    minimumWidth: 540; minimumHeight: 620
    title: "Baker Calc"
    color: theme.background
    Material.theme: theme.light ? Material.Light : Material.Dark
    Material.accent: theme.accent
    Material.foreground: theme.foreground
    Material.background: theme.background
    property int chosen: 0
    property bool home: true
    onHomeChanged: if (home) contentItem.forceActiveFocus()
    property int angle: 0
    property int formatIndex: 0
    property var angles: ["DEG","RAD","GRAD"]
    property var formats: ["Auto","Fraction","Scientific","Engineering"]
    property var history: []
    property int cursor: 0
    property bool error: false
    property string answer: ""
    readonly property color surface: Qt.tint(theme.background, Qt.alpha(theme.foreground,0.075))
    readonly property var modes: [
      ["Calculate","√x",["Arithmetic|sqrt(2)+sin(30)","Degrees, minutes, seconds|dms(12.75)","Derivative at x = 2|x^3;2","Definite integral|x^2;0;3","Convert units|12 inch to cm","Combinations|combinations(10,3)","Store variable|A=42","Physical constants|speedOfLight / 2","Inverse sine|asin(0.5)","Hyperbolic cosine|cosh(1)","Log base 2|log(8,2)","Nth root|nthRoot(81,4)","Permutations|permutations(10,3)","Greatest common divisor|gcd(24,18)"]],
      ["Statistics","Σ",["Mean|mean([1,2,3])","Linear regression • a,b|regression([1,2,3],[3,5,7])","Quadratic • a,b,c|regression([1,2,3],[1,4,9],2)","Sample deviation|std([2,4,6])","Median|median([1,4,6])","Correlation|corr([1,2,3],[2,4,5])","Variance|variance([1,2,3])"]],
      ["Distribution","P(x)",["Normal density|normalPDF(1,0,1)","Normal cumulative|normalCDF(1,0,1)","Inverse normal|invNormal(0.95,0,1)","Binomial probability|binPDF(3,10,0.5)","Binomial cumulative|binCDF(3,10,0.5)","Poisson probability|poisPDF(3,2)","Poisson cumulative|poisCDF(3,2)"]],
      ["Spreadsheet","A1",["Cells A1 to E45|A1=2;B1=3;C1=A1*B1","Column sum|A1=4;A2=8;A3=sum(A1,A2)"]],
      ["Table","f(x)",["Function; start; end; step|x^2;-3;3;1","Two functions|[x,x^2];0;5;1"]],
      ["Equation","x =",["Numeric solver; initial guess|x^2=2;1","Polynomial roots|roots([1,-3,2])","Quartic|roots([1,0,0,0,-1])","Linear system|lusolve([[2,1],[1,-1]],[5,1])"]],
      ["Inequality","x ≤",["Polynomial coefficients; sign|1,0,-4;<","Include endpoints|1,-3,2;>="]],
      ["Complex","a+bi",["Imaginary unit|(2+3i)^2","Conjugate|conj(2+3i)","Argument|arg(1+i)","Polar to rectangular|polar(2,45)"]],
      ["Base-N","101",["Convert integer|0xFF","Binary|0b10101","Bitwise AND|bitAnd(13,7)","Bitwise OR|bitOr(2,4)","Exclusive OR|bitXor(3,2)"]],
      ["Matrix","[A]",["Inverse|inv([[1,2],[3,4]])","Determinant|det([[1,2],[3,4]])","Transpose|transpose([[1,2],[3,4]])","Product|[[2,3],[1,4]]*[1,2]"]],
      ["Vector","u·v",["Dot product|dot([1,2],[3,4])","Cross product|cross([1,0,0],[0,1,0])","Magnitude|norm([3,4])"]],
      ["Math Box","±",["Dice rolls|dice(10)","Coin flips|coins(10)","Verify|2^5==32"]]
    ]
    property var mode: modes[chosen]
    function selectMode(n) {
        if (backend.busy) return
        chosen=n; home=false; answer=""; entry.text=""; entry.forceActiveFocus()
    }
    function run() {
        if (!entry.text.trim() || backend.busy) return
        history = history.concat([entry.text]).slice(-100)
        cursor=history.length
        backend.calculate(mode[0],entry.text,angles[angle],formats[formatIndex])
    }
    function keyAction(k) {
        if (k==="EXE") run()
        else if (k==="AC") { entry.clear(); answer="" }
        else if (k==="DEL") {
            if (entry.selectedText.length) entry.remove(entry.selectionStart,entry.selectionEnd)
            else entry.remove(Math.max(0,entry.cursorPosition-1),entry.cursorPosition)
        }
        else if (k==="HOME") home=true
        else if (k==="CATALOG") { catalog.currentIndex=0; popup.open() }
        else if (k===angles[angle]) angle=(angle+1)%angles.length
        else if (k===formats[formatIndex]) formatIndex=(formatIndex+1)%formats.length
        else {
            if (entry.selectedText.length) entry.remove(entry.selectionStart,entry.selectionEnd)
            entry.insert(entry.cursorPosition,k)
        }
        if (!home && !popup.visible) entry.forceActiveFocus()
    }
    Connections {
        target: backend
        function onAnswer(text, failed) { win.answer=text; win.error=failed }
    }
    Shortcut { sequence: "Home"; onActivated: { popup.close(); win.home=true } }
    Shortcut { sequence: "Escape"; enabled: !popup.visible; onActivated: win.home=true }
    Shortcut { sequence: "F1"; enabled: !win.home; onActivated: win.keyAction("CATALOG") }
    Shortcut { sequence: "F2"; enabled: !win.home; onActivated: win.angle=(win.angle+1)%3 }
    Shortcut { sequence: "F3"; enabled: !win.home; onActivated: win.formatIndex=(win.formatIndex+1)%4 }
    Shortcut { sequence: "Left"; enabled: win.home; onActivated: win.chosen=(win.chosen+11)%12 }
    Shortcut { sequence: "Right"; enabled: win.home; onActivated: win.chosen=(win.chosen+1)%12 }
    Shortcut { sequence: "Down"; enabled: win.home; onActivated: win.chosen=(win.chosen+3)%12 }
    Shortcut { sequence: "Up"; enabled: win.home; onActivated: win.chosen=(win.chosen+9)%12 }
    Shortcut { sequence: "Return"; enabled: win.home; onActivated: win.selectMode(win.chosen) }
    Shortcut { sequence: "Enter"; enabled: win.home; onActivated: win.selectMode(win.chosen) }
    ColumnLayout {
        anchors.fill: parent; anchors.margins: 24; spacing: 14
        RowLayout {
            Layout.fillWidth: true
            Label { text: "BAKER   /   CALC"; font.letterSpacing: 2; font.bold: true; color: theme.accent }
            Item { Layout.fillWidth: true }
            Label { objectName: "mode"; text: win.home ? qsTr("HOME") : win.mode[0]; font.bold: true }
        }
        GridLayout {
            visible: win.home
            Layout.fillWidth: true; Layout.fillHeight: true
            columns: 3; columnSpacing: 10; rowSpacing: 10
            Repeater {
                model: win.modes
                Rectangle {
                    required property int index
                    required property var modelData
                    Layout.fillWidth: true; Layout.fillHeight: true
                    Layout.preferredWidth: 1; Layout.preferredHeight: 1
                    radius: Math.max(10,theme.radius)
                    color: index===win.chosen ? theme.accent : win.surface
                    border.color: hover.containsMouse ? theme.accent : "transparent"
                    Column {
                        anchors.centerIn: parent; spacing: 12
                        Label {
                            anchors.horizontalCenter: parent.horizontalCenter
                            text: modelData[1]; font.pixelSize: 30; font.family: "monospace"
                            color: index===win.chosen ? theme.accentForeground : theme.accent
                        }
                        Label {
                            anchors.horizontalCenter: parent.horizontalCenter
                            text: modelData[0]; font.pixelSize: 15
                            color: index===win.chosen ? theme.accentForeground : theme.foreground
                        }
                    }
                    MouseArea { id: hover; anchors.fill: parent; hoverEnabled: true; onClicked: win.selectMode(index) }
                }
            }
        }
        ColumnLayout {
            visible: !win.home; Layout.fillHeight: true; Layout.fillWidth: true
            TextField {
                id: entry
                objectName: "entry"
                Layout.fillWidth: true; font.pixelSize: 21; maximumLength: 512
                placeholderText: win.mode[2][0].split("|")[1]
                onAccepted: win.run()
                Keys.onUpPressed: if (win.cursor>0) text=win.history[--win.cursor]
                Keys.onDownPressed: if (win.cursor<win.history.length) text=win.history[++win.cursor] || ""
            }
            ScrollView {
                Layout.fillWidth: true; Layout.fillHeight: true; Layout.minimumHeight: 90
                clip: true
                TextArea {
                    objectName: "result"
                    text: backend.busy ? "…" : win.answer
                    color: win.error ? "#f38ba8" : theme.accent
                    font.family: "monospace"; font.pixelSize: 21
                    wrapMode: TextEdit.Wrap; readOnly: true; selectByMouse: true
                    background: Rectangle { color: win.surface; radius: 14 }
                }
            }
            GridLayout {
                Layout.fillWidth: true; columns: 6; columnSpacing: 6; rowSpacing: 6
                Repeater {
                    model: ["HOME","CATALOG",win.angles[win.angle],win.formats[win.formatIndex],"DEL","AC",
                      "sin(","cos(","tan(","log10(","ln(","sqrt(","(",")","^","!","π","Ans",
                      "7","8","9","÷","[","]","4","5","6","×",",",";","1","2","3","-","x","i",
                      "0",".","e","+","=","EXE"]
                    Rectangle {
                        required property string modelData
                        required property int index
                        Layout.fillWidth: true; Layout.preferredWidth: 1; Layout.preferredHeight: 46
                        radius: 10
                        color: index===41 ? theme.accent : mouse.pressed ? Qt.alpha(theme.accent,0.4) : win.surface
                        Label {
                            anchors.centerIn: parent; width: parent.width-4
                            text: modelData; horizontalAlignment: Text.AlignHCenter
                            font.pixelSize: index<6 ? 12 : 17; fontSizeMode: Text.Fit; minimumPixelSize: 9
                            color: index===41 ? theme.accentForeground : index<12 ? theme.accent : theme.foreground
                        }
                        MouseArea { id: mouse; anchors.fill: parent; onClicked: win.keyAction(modelData) }
                    }
                }
            }
        }
        Label {
            Layout.alignment: Qt.AlignHCenter; font.pixelSize: 12; opacity: .78
            text: win.home ? "↑ ↓ ← →    Select      •      Enter    Open" : "Esc   Home     F1   Catalog     F2   Angle     F3   Format     ↑ ↓   History"
        }
    }
    Popup {
        id: popup
        anchors.centerIn: parent
        width: win.width-64; height: win.height-120; focus: true
        background: Rectangle { radius: 16; color: win.surface; border.color: theme.accent }
        onOpened: catalog.forceActiveFocus()
        onClosed: entry.forceActiveFocus()
        contentItem: ListView {
            id: catalog
            model: win.mode[2]
            clip: true
            function choose(i) {
                entry.text=model[i].split("|")[1]
                entry.selectAll()
                popup.close()
            }
            Keys.onReturnPressed: choose(currentIndex)
            Keys.onEnterPressed: choose(currentIndex)
            delegate: ItemDelegate {
                required property int index
                required property string modelData
                width: catalog.width
                highlighted: index===catalog.currentIndex
                text: modelData.replace("|","     ")
                onClicked: catalog.choose(index)
            }
        }
    }
}
