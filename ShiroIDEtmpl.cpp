#include "ShiroIDEtmpl.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdlib>

using std::to_string;

// ---------------- setup ----------------
ShiroIDE::ShiroIDE(const sf::Font &monoFont, const sf::Font &displayFont)
    : mono(&monoFont), display(&displayFont)
{
    cw = mono->getGlyph(U'M', 14, false).advance;
    showMessage("wut u want me to like give you the code or smth");
    lines.push_back("FINE then... just delete this... Newbie scum...");

    row = 1;
    col = len(row);
    scrollRow = 0;
    
    applied_ = pending_;
}

bool ShiroIDE::focused() const { return focused_; }
void ShiroIDE::blur() { focused_ = false; }
void ShiroIDE::setRank(char c) { rank_ = c; }
const AttackParams &ShiroIDE::pending() const { return pending_; }
const AttackParams &ShiroIDE::applied() const { return applied_; }

// The message is a // comment, so it never causes a parse error
void ShiroIDE::showMessage(const string &msg)
{
    lines = {("// " + msg).substr(0, maxCols)};
    row = 0;
    col = len(0);
    scrollRow = 0;
    showingMessage_ = true;
    parse();
}

void ShiroIDE::update(float dt, sf::Vector2f mouse, bool busy)
{
    blink += dt;
    mouse_ = mouse;
    busy_ = busy;
}

// ---------------- input (SFML 3) ----------------
ShiroIDE::Action ShiroIDE::handleEvent(const sf::Event &e)
{
    if (const auto *m = e.getIf<sf::Event::MouseButtonPressed>())
    {
        if (m->button != sf::Mouse::Button::Left)
            return Action::None;

        sf::Vector2f p(m->position);

        if (buildRect.contains(p))
            return tryBuild();

        focused_ = codeRect.contains(p);
        if (focused_ && !showingMessage_)
            placeCursor(p);
    }
    else if (const auto *wheel = e.getIf<sf::Event::MouseWheelScrolled>())
    {
        if (codeRect.contains(mouse_))
        {
            scrollRow -= (wheel->delta > 0.f) ? 2 : -2;
            clampScroll();
        }
    }
    else if (const auto *k = e.getIf<sf::Event::KeyPressed>())
    {
        if (k->code == sf::Keyboard::Key::F5)
            return tryBuild();

        if (!focused_)
            return Action::None;

        if (k->code == sf::Keyboard::Key::Escape)
            blur();
        else if (k->control && k->code == sf::Keyboard::Key::Backspace)
        {
            clearEditor(); // shortcut: clear and keep fighting
            blur();
            return Action::ContinueFight;
        }
        else if (k->control && k->code == sf::Keyboard::Key::Enter)
            return tryBuild();
        else if (k->control && k->code == sf::Keyboard::Key::V)
            paste();
        else if (k->code == sf::Keyboard::Key::Backspace)
            return backspace();
        else if (k->code == sf::Keyboard::Key::Delete)
            del();
        else if (k->code == sf::Keyboard::Key::Enter)
            newline();
        else if (k->code == sf::Keyboard::Key::Tab)
        {
            for (int i = 0; i < 4; i++)
                insertChar(' ');
        }
        else
            moveCursor(k->code);
    }
    else if (const auto *t = e.getIf<sf::Event::TextEntered>())
    {
        if (focused_ && t->unicode >= 32 && t->unicode < 127)
            insertChar(static_cast<char>(t->unicode));
    }

    return Action::None;
}

// ---------------- helpers ----------------
string ShiroIDE::trim(const string &s)
{
    auto a = s.find_first_not_of(" \t");
    if (a == string::npos)
        return "";
    auto b = s.find_last_not_of(" \t");
    return s.substr(a, b - a + 1);
}

int ShiroIDE::len(int r) const
{
    return static_cast<int>(lines[r].size());
}

void ShiroIDE::box(sf::RenderWindow &w, float x, float y, float wd, float h,
                   sf::Color fill, sf::Color outline, float thick) const
{
    sf::RectangleShape r({wd, h});
    r.setPosition({x, y});
    r.setFillColor(fill);
    r.setOutlineColor(outline);
    r.setOutlineThickness(thick);
    w.draw(r);
}

void ShiroIDE::text(sf::RenderWindow &w, const string &s, float x, float y,
                    unsigned size, sf::Color c, bool useDisplay) const
{
    sf::Text t(useDisplay ? *display : *mono, s, size);
    t.setFillColor(c);
    t.setPosition({x, y});
    w.draw(t);
}

void ShiroIDE::drawCode(sf::RenderWindow &w, const string &s, float x, float y) const
{
    auto word = [](char ch)
    { return std::isalnum(static_cast<unsigned char>(ch)) || ch == '_'; };

    std::size_t i = 0;
    while (i < s.size())
    {
        std::size_t start = i;
        sf::Color c(215, 225, 235);

        if (s.compare(i, 2, "//") == 0)
        {
            i = s.size();
            c = sf::Color::White;
        }
        else if (word(s[i]))
        {
            while (i < s.size() && (word(s[i]) || s[i] == '.'))
                i++;

            if (std::isdigit(static_cast<unsigned char>(s[start])))
                c = Syntax::orange;
            else if (isKeyword(s.substr(start, i - start)))
                c = Syntax::keyword;
        }
        else
            i++;

        text(w, s.substr(start, i - start), x + start * cw, y, 14, c);
    }
}

// ---------------- editing ----------------
void ShiroIDE::edited()
{
    parse();
    moved();
}

void ShiroIDE::moved()
{
    blink = 0.f;
    ensureVisible();
}

void ShiroIDE::ensureVisible()
{
    if (row < scrollRow)
        scrollRow = row;
    if (row >= scrollRow + visibleRows)
        scrollRow = row - visibleRows + 1;
    clampScroll();
}

void ShiroIDE::clampScroll()
{
    int maxScroll = std::max(0, static_cast<int>(lines.size()) - visibleRows);
    scrollRow = std::clamp(scrollRow, 0, maxScroll);
}

void ShiroIDE::clearEditor()
{
    lines = {""};
    row = col = scrollRow = 0;
    showingMessage_ = false;
    edited();
}

void ShiroIDE::dismissMessage()
{
    if (showingMessage_)
        clearEditor();
}

void ShiroIDE::insertChar(char c)
{
    dismissMessage(); // message disappears when the player types

    if (len(row) >= maxCols)
        return;

    lines[row].insert(col, 1, c);
    col++;
    edited();
}

void ShiroIDE::newline()
{
    dismissMessage();

    if (static_cast<int>(lines.size()) >= maxRows)
        return;

    string tail = lines[row].substr(col);
    lines[row].erase(col);
    lines.insert(lines.begin() + row + 1, tail);
    row++;
    col = 0;
    edited();
}

ShiroIDE::Action ShiroIDE::backspace()
{
    if (col > 0)
    {
        lines[row].erase(col - 1, 1);
        col--;
    }
    else if (row > 0)
    {
        int prevLen = len(row - 1);
        if (prevLen + len(row) > maxCols)
            return Action::None;

        lines[row - 1] += lines[row];
        lines.erase(lines.begin() + row);
        row--;
        col = prevLen;
    }
    // backspaced the whole message: give them the code, open the tutorial
    if (showingMessage_ && lines.size() == 1 && lines[0].empty())
    {
        showingMessage_ = false;
        lines = {"// Your code is hurting me yknow",
                 "int bullets = 5;",
                 "float speed = 8.0f;",
                 "float spread = 20.0f;"};
        row = static_cast<int>(lines.size()) - 1;
        col = len(row);
        edited();
        return Action::OpenTutorial;
    }

    edited();
    return Action::None;
}

void ShiroIDE::del()
{
    dismissMessage();

    if (col < len(row))
        lines[row].erase(col, 1);
    else if (row + 1 < static_cast<int>(lines.size()) &&
             len(row) + len(row + 1) <= maxCols)
    {
        lines[row] += lines[row + 1];
        lines.erase(lines.begin() + row + 1);
    }
    edited();
}

void ShiroIDE::paste()
{
    for (char c : string(getClipboardText()))
    {
        if (c == '\n')
            newline();
        else if (c == '\t')
        {
            for (int i = 0; i < 4; i++)
                insertChar(' ');
        }
        else if (c >= 32 && c < 127)
            insertChar(c);
    }
}

void ShiroIDE::moveCursor(sf::Keyboard::Key key)
{
    if (showingMessage_)
        return;

    int last = static_cast<int>(lines.size()) - 1;

    if (key == sf::Keyboard::Key::Left)
        col = std::max(0, col - 1);
    else if (key == sf::Keyboard::Key::Right)
        col++;
    else if (key == sf::Keyboard::Key::Up)
        row = std::max(0, row - 1);
    else if (key == sf::Keyboard::Key::Down)
        row = std::min(last, row + 1);
    else if (key == sf::Keyboard::Key::Home)
        col = 0;
    else if (key == sf::Keyboard::Key::End)
        col = len(row);
    else
        return;

    col = std::min(col, len(row));
    moved();
}

void ShiroIDE::placeCursor(sf::Vector2f p)
{
    int r = scrollRow + static_cast<int>((p.y - textTop) / lineH);
    row = std::clamp(r, 0, static_cast<int>(lines.size()) - 1);
    int c = static_cast<int>(std::lround((p.x - textLeft) / cw));
    col = std::clamp(c, 0, len(row));
    blink = 0.f;
}

ShiroIDE::Action ShiroIDE::tryBuild()
{
    if (busy_)
        return Action::None;

    bool nothingTyped =
        showingMessage_ ||
        std::all_of(lines.begin(), lines.end(),
                    [](const string &line) { return trim(line).empty(); });

    if (!nothingTyped && !hasError)
    {
        failedBuilds_ = 0;
        applied_ = pending_;
        blur();
        return Action::Build;
    }

    ++failedBuilds_;

    // 5th failed try with nothing typed: show the second message once
    if (failedBuilds_ >= 5 && nothingTyped && !fineShown_)
    {
        fineShown_ = true;
        showMessage("FINE then... just delete this? Newbie...");
        focused_ = true;
    }

    return Action::None;
}

// ---------------- parsing ----------------
void ShiroIDE::addDiag(int line, const string &msg, bool error)
{
    diags.push_back({line, msg, error});
    hasError = hasError || error;
}

// Add new player variables here
bool ShiroIDE::applyVariable(AttackParams &p, const string &name, float v)
{
    if (name == "bullets")
        p.bullets = static_cast<int>(std::lround(std::clamp(v, 1.f, 50.f)));
    else if (name == "speed")
        p.speed = std::clamp(v, 0.1f, 30.f);
    else if (name == "spread")
        p.spread = std::clamp(v, 0.f, 360.f);
    else
        return false;
    return true;
}

void ShiroIDE::parse()
{
    diags.clear();
    hasError = false;
    AttackParams p = pending_;

    for (int i = 0; i < static_cast<int>(lines.size()); i++)
    {
        string s = trim(lines[i].substr(0, lines[i].find("//")));
        if (s.empty())
            continue;

        if (s.back() != ';')
        {
            addDiag(i, "missing ';'", true);
            continue;
        }
        s.pop_back();

        auto eq = s.find('=');
        if (eq == string::npos)
        {
            addDiag(i, "expected 'name = value;'", true);
            continue;
        }

        string left = trim(s.substr(0, eq));
        string right = trim(s.substr(eq + 1));
        auto sp = left.find_last_of(" \t");
        string name = (sp == string::npos) ? left : left.substr(sp + 1);

        if (!right.empty() && (right.back() == 'f' || right.back() == 'F'))
            right.pop_back();

        char *end = nullptr;
        float v = std::strtof(right.c_str(), &end);

        if (right.empty() || *end != '\0' || !std::isfinite(v))
            addDiag(i, "'" + right + "' is not a number", true);
        else if (!applyVariable(p, name, v))
            addDiag(i, "unknown variable '" + name + "'", true);
    }

    pending_ = p;
}

// ---------------- draw ----------------
void ShiroIDE::draw(sf::RenderWindow &w) const
{
    box(w, 730, 70, 532, 590, sf::Color(2, 6, 13, 248),
        focused_ ? pink : dim, 2.f);
    text(w, "SHIRO_IDE", 748, 84, 14, pink, true);
    text(w, string("RANK ") + rank_, 1180, 84, 13, letterColor(rank_));

    box(w, 746, 118, 500, 300, sf::Color(1, 4, 10), focused_ ? cyan : dim, 1.f);

    int last = std::min(static_cast<int>(lines.size()), scrollRow + visibleRows);
    for (int r = scrollRow; r < last; r++)
    {
        float y = textTop + (r - scrollRow) * lineH;
        text(w, to_string(r + 1), 756, y + 2, 11, dim);
        drawCode(w, lines[r], textLeft, y);
    }

    if (focused_ && row >= scrollRow && row < scrollRow + visibleRows &&
        std::fmod(blink, 1.f) < 0.6f)
        box(w, textLeft + col * cw, textTop + (row - scrollRow) * lineH, 2, 16, cyan);

    if (!diags.empty())
        text(w, "ERR line " + to_string(diags[0].line + 1) + ": " + diags[0].msg,
             748, 430, 11, red);
    else
        text(w, "OK compiles clean", 748, 430, 11, cyan);

    box(w, 746, 460, 500, 66, sf::Color(6, 10, 20), hasError ? red : pink, 2.f);
    text(w, busy_ ? "CASTING..." : hasError ? "FIX ERRORS" : "BUILD // EXECUTE",
         766, 480, 20, sf::Color::White, true);

    text(w, "CTRL+BACKSPACE clear + fight  |  CTRL+ENTER / F5 build",
         748, 641, 10, dim);
}
