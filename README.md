**Language / Язык / Sprache:** [English](#librecad) | [Русский](#librecad-ru) | [Deutsch](#librecad-de)

---

# LibreCAD 2.1 [![Build Status](https://travis-ci.org)](https://travis-ci.org)

[LibreCAD 2.1](https://www.librecad.org) is a 2D CAD drawing tool
based on the [LibreCAD](https://www.librecad.org) based on the community edition of [QCAD](https://www.qcad.org).
LibreCAD 2.1 uses the cross-platform framework [Qt5](https://www.qt.io/download-open-source/), which means it works with most operating systems.
The user interface is translated in 30 languages. (https://translate.librecad.org.).
Released under GPLv3.

LibreCAD 2.1 is free software. You can redistribute it and/or modify it under the terms of the [GNU General Public License version 3](https://www.gnu.org/licenses/gpl-3.0.html) (GPLv3)
as published by the Free Software Foundation.

Please read the [LICENSE](LC_LICENSE) file for additional information.

The master branch represents the LibreCAD 2.1 code.

The 2.1 branch will be the last to support Qt4 and Qt 5.6.3.

The 2.0 branch will be the last to support the QCAD toolbar.

(https://travis-ci.org/LibreCAD/LibreCAD.svg?branch=2.1)](https://travis-ci.org/LibreCAD/LibreCAD)

## DXF Converter

LibreCAD 2.1 use [libdxfrw] library. And you can use LibreCAD 2.1 as DXF to a PDF, PNG or SVG converter. For example, you can use this command to convert a `foo.dxf` to `foo.pdf`, `foo.png`, or `foo.svg`:

```
$ librecad dxf2pdf foo.dxf
$ librecad dxf2png foo.dxf
$ librecad dxf2svg foo.dxf
```

* **Source & Downloads:** [GitHub](https://github.com), [SourceForge](https://sourceforge.net) [2], [libdxfrw](https://sourceforge.net) [1]
* **Support & Docs:** [Wiki](https://librecad.org), [Forum](http://librecad.org), [Gitter](https://gitter.im), [Contribute](https://github.com/wiki/Becoming-a-developer), [Resources](https://github.com) [5]

## Releases and Milestones

### Releases
- [Releases and Prereleases](https://github.com/LibreCAD/LibreCAD/releases)
### Latest Builds
- [2.2.2_alpha-latest](https://github.com/LibreCAD/LibreCAD/releases/tag/2.2.2_alpha-latest)
- [2.2.1.x latest](https://github.com/LibreCAD/LibreCAD/releases/tag/2.2.1-latest)

  For macOS arm64 builds, the app is __NOT__ signed. To workaround the "damaged" error ([#2162](https://github.com/LibreCAD/LibreCAD/issues/2162)):
  ```bash
  xattr -rc LibreCAD.app
  sudo codesign --force --deep --sign - LibreCAD.app
  ```
[→ **Download** ←](https://github.com/LibreCAD/LibreCAD/wiki/Download)


## Built with libdxfrw
[`libdxfrw`](https://github.com/LibreCAD/libdxfrw) is an associated project that allows LibreCAD to read DXF and DWG files.


## Requests and Bug Reports

- [GitHub Issues (preferred)](https://github.com/LibreCAD/LibreCAD/issues)
- [SourceForge tickets (disabled)](https://sourceforge.net/p/librecad/_list/tickets?source=navbar)


## Users Documentation

- [Users Manual](https://librecad.readthedocs.io/)
- [Wiki Main Page](https://dokuwiki.librecad.org/)


## Questions or Comments

- [LibreCAD's Forum](https://forum.librecad.org/)
- IRC: [#librecad](https://web.libera.chat/#librecad) at libera.chat


## Building

### Requirements

- [Qt](https://www.qt.io/download-open-source/) 6.4.0+ (MinGW version on Windows)
- [Boost](https://www.boost.org/) 1.55.0+

More information: [Build from source](https://github.com/LibreCAD/LibreCAD/wiki/Build-from-source)

### Building Unit Tests

To build unit tests (e.g., for `rs_math.cpp`), enable the `BUILD_TESTS` flag:

```bash
cmake -DBUILD_TESTS=ON ..
make
./build/librecad_tests
```


## Contributing

[Git and GitHub](https://github.com/LibreCAD/LibreCAD/wiki/Git-and-GitHub)

[Becoming a developer](https://github.com/LibreCAD/LibreCAD/wiki/Becoming-a-developer)

There is a [resources repository](https://github.com/LibreCAD/Resources) for people that want to indirectly
contribute to the project by supplying icons, stylesheets, documentation, templates...

Associated downloads: <https://sourceforge.net/projects/librecad/files/Resources/>




---

<a name="librecad-ru"></a>
# LibreCAD (Русский)

**LibreCAD 2.1** — программа двумерного (2D) проектирования, основанная на LibreCAD, которая основана на базе QCAD. Использует Qt5 и переведена на 30 языков. Выпускается под лицензией GPLv3. Данная версия базируется на ветке LibreCAD 2.1 с небольшими улучшениями. Чтение DWG поддерживается через [libdxfrw][1].
* **Исходный код и загрузка:** [GitHub](https://github.com/PushKK/LibreCAD-2.1), [SourceForge][2]
* **Документация и помощь:** [Wiki Главная](https://librecad.org), [Руководство пользователя](https://docs.librecad.org/en/latest/), [Форум](http://librecad.org), [Gitter](https://gitter.im)
* **Разработка:** [Как стать разработчиком](https://github.com/wiki/Becoming-a-developer), [Репозиторий ресурсов][5]

---

<a name="librecad-de"></a>
# LibreCAD (Deutsch)

**LibreCAD** ist ein freies 2D-CAD-Zeichenprogramm auf QCAD-Basis (Qt5-Framework, GPLv3, 40 Sprachen). Diese Version basiert auf LibreCAD 2.1 mit erweiterten Funktionen. DWG-Dateien werden via [libdxfrw][1] unterstützt.
* **Quellcode & Downloads:** [GitHub](https://github.com/PushKK/LibreCAD-2.1), [SourceForge][2]
* **Dokumentation & Hilfe:** [Wiki Hauptseite](https://librecad.org), [Benutzerhandbuch](https://docs.librecad.org/de/latest/), [Forum](http://librecad.org), [Gitter](https://gitter.im)
* **Mitwirken:** [Entwickler werden](https://github.com/wiki/Becoming-a-developer), [Ressourcen-Repository][5]
