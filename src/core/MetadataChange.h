#pragma once
#include <QString>
#include <QStringList>
#include "CoreLibExport.h"

// The descriptive fields the user typed in the Metadata section.
//
// Intent only, like DateChange and GeoChange: TagRecipe turns it into
// arguments, and the same value drives the preview and the write.
//
// **An empty field means "leave it alone", never "clear it".** One text box
// cannot mean both, and silently wiping a copyright because a box was left
// blank is not a mistake worth risking. Clearing is the Privacy section's job.
struct CORELIB_EXPORT MetadataChange {
    QString copyright;   // EXIF:Copyright, XMP-dc:Rights, IPTC:CopyrightNotice
    QString creator;     // EXIF:Artist, XMP-dc:Creator, IPTC:By-line
    QString credit;      // IPTC:Credit, XMP-photoshop:Credit
    QString caption;     // EXIF:ImageDescription, XMP-dc:Description, IPTC:Caption-Abstract

    // Replaces whatever set the file carries rather than adding to it. Measured
    // on 13.59: assigning a list tag in a command replaces its previous
    // contents, while several assignments *within* one command accumulate -
    // which is exactly the behaviour needed to write a set in one pass.
    QStringList keywords;

    bool isNoop() const {
        return copyright.isEmpty() && creator.isEmpty() && credit.isEmpty() &&
               caption.isEmpty() && keywords.isEmpty();
    }
};
