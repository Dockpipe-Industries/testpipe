#pragma once

namespace qualification {

constexpr auto style = R"QSS(
QDialog#dashboard { background: #10151e; }
#dashboard QWidget { color: #e7edf7; font-size: 13px; }
#dashboard QLabel { background: transparent; border: none; padding: 0; }
#dashboard QLabel#title { font-size: 25px; font-weight: 700; }
#dashboard QLabel#eyebrow { color: #84baff; font-size: 11px; font-weight: 700; letter-spacing: 1px; }
#dashboard QLabel#muted { color: #a0afc4; font-size: 12px; }
#dashboard QLabel#test { font-size: 18px; font-weight: 600; }
#dashboard QFrame#panel { background: #181f2a; border: 1px solid #2c3747; border-radius: 12px; }
#dashboard QPushButton, #dashboard QLineEdit, #dashboard QComboBox {
    color: #dee7f4; background: #202a39; border: 1px solid #374559;
    border-radius: 7px; padding: 0 12px; min-height: 34px;
}
#dashboard QLineEdit { background: #111822; selection-background-color: #245daf; }
#dashboard QPushButton { font-weight: 600; }
#dashboard QPushButton:hover, #dashboard QComboBox:hover { background: #29384d; }
#dashboard QPushButton:focus, #dashboard QLineEdit:focus, #dashboard QComboBox:focus { border-color: #79afff; }
#dashboard QPushButton:checked { background: #203756; color: #93c2ff; border-color: #426899; }
#dashboard QPushButton#primary { color: #08182d; background: #85baff; border-color: #85baff; }
#dashboard QPushButton#primary:hover { background: #a4cdff; }
#dashboard QPushButton:disabled, #dashboard QPushButton#primary:disabled { color: #8696ad; background: #233044; border-color: #303f54; }
#dashboard QComboBox { padding-right: 26px; }
#dashboard QComboBox::drop-down { border: none; width: 20px; }
#dashboard QComboBox::down-arrow { image: none; }
#dashboard QComboBox QAbstractItemView { background: #202a39; selection-background-color: #315481; }
#dashboard QTreeView::item { height: 40px; }
#dashboard QTabBar::tab { background: #202a39; padding: 9px; }
#dashboard QTabBar::tab:selected { background: #315481; }
#dashboard QTreeView, #dashboard QTableView, #dashboard QPlainTextEdit {
    border: none; background: #181f2a; alternate-background-color: #1b2431;
    selection-background-color: #2a4466; selection-color: #f3f7ff; padding: 0;
}
#dashboard QPlainTextEdit { background: #111822; border-radius: 7px; padding: 10px; }
#dashboard QHeaderView:vertical { background: #181f2a; }
#dashboard QHeaderView, #dashboard QTableCornerButton::section { background: #202a39; border: none; }
#dashboard QHeaderView::section {
    color: #afc0d6; background: #202a39; border: none; font-weight: 600; padding: 6px;
}
#dashboard QHeaderView::section:vertical { background: #181f2a; color: #e3eaf4; padding: 0 12px; }
#dashboard QScrollBar { background: #131b26; border: none; }
#dashboard QScrollBar:vertical { width: 10px; }
#dashboard QScrollBar:horizontal { height: 10px; }
#dashboard QScrollBar::handle { background: #465671; border-radius: 4px; min-width: 24px; min-height: 24px; }
#dashboard QScrollBar::add-line, #dashboard QScrollBar::sub-line { width: 0; height: 0; }
#dashboard QSplitter::handle { background: transparent; }
)QSS";

} // namespace qualification
