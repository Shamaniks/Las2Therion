# User Guide Documentation Principles

**Version:** 1.0.0  
**Scope:** User guides and practical instructions for Las2Therion

## 1. Purpose

This document defines the principles and requirements for creating, maintaining, verifying, and distributing user guides for Las2Therion.

User guides are intended to help users install, configure, and operate the software without requiring knowledge of its internal architecture or implementation.

The primary goal is practical usability: a reader must be able to complete the described task by following the instructions without having to guess missing steps or rely on undocumented knowledge.

## 2. Format and Distribution

### 2.1. PDF as the distribution format

PDF is the standard distribution format for Las2Therion user guides.

PDF is preferred because it provides:

- Reliable placement of screenshots, illustrations, and annotations.
- Consistent page layout across platforms.
- Convenient downloading, sharing, and offline access.
- Print-friendly presentation.

Screenshots and illustrations must be embedded directly in the PDF rather than referenced through external image links.

### 2.2. Editable source files

User guides must have editable source files stored in the project repository.

PDF files are generated distribution artifacts. They must not be the only maintained representation of a guide.

The source format and PDF generation workflow may be selected according to practical needs, provided that the resulting PDF meets these principles.

## 3. Language and Translation

### 3.1. English as the canonical language

All user guides must initially be written in English.

The English version is the canonical source of truth for the guide's content.

### 3.2. Translation workflow

Translations must be created only after the English original has been completed.

Translations must preserve:

- The original meaning and technical accuracy.
- The sequence of actions.
- Warnings and important notes.
- Screenshot references and their explanations.
- Document structure and navigation.

Do not independently modify instructions in translated versions.

If an error or improvement is identified while translating, correct the English original first and then propagate the change to translations.

### 3.3. Technical terminology

Do not translate commands, code, file paths, filenames, identifiers, parameter names, or other literal technical values.

Actual interface labels should retain their original wording when necessary to help users locate the corresponding controls. A localized explanation may be provided alongside the original label.

### 3.4. Translation synchronization

Every translation must correspond to a specific version of its English original.

The relationship between the translation and its source version must be identifiable.

Translations must be reviewed when their English source changes. Outdated translations must not be presented as synchronized with the current original.

## 4. Repository Organization

The documentation directory must follow this structure:

```text
docs/
└── guides/
    ├── GUIDE_DOCUMENTATION.md
    ├── installation.pdf
    ├── cloudcompare-plugin.pdf
    ├── standalone-gui.pdf
    │
    └── translations/
        ├── ru/
        │   ├── installation.pdf
        │   ├── cloudcompare-plugin.pdf
        │   └── standalone-gui.pdf
        │
        └── <locale>/
            └── ...
```

Rules:

- `docs/guides/` contains canonical English guides.
- `docs/guides/translations/<locale>/` contains translated guides.
- Original and translated guides must use matching filenames.
- Locale directory names must use standard locale identifiers where applicable.
- Editable source files must be maintained alongside the corresponding guides or in a clearly organized source directory within the same documentation structure.
- Generated PDF files must remain associated with their editable sources.

## 5. Step-by-Step Instruction Completeness

### 5.1. No omitted steps

Instructions must describe every action necessary to complete the intended task.

Do not assume that users:

- Already know the application interface.
- Understand undocumented operations.
- Have completed steps that are not explicitly mentioned.
- Can infer the correct configuration from vague descriptions.

Avoid vague instructions such as "configure the application appropriately" unless the exact configuration is explained.

### 5.2. Explicit actions

Each procedural step must clearly identify:

- Where the user should go or what they should open.
- Which control, menu, field, or file they should interact with.
- What action they should perform.
- What value or option they should select or enter, where applicable.
- What result they should expect.

When an action depends on the result of a previous step, make that dependency clear.

### 5.3. Expected results

For important steps, describe what the user should see after performing the action.

This helps users distinguish successful execution from unexpected behavior and makes it easier to identify where a procedure has gone wrong.

### 5.4. Starting conditions

Specify relevant prerequisites and starting conditions.

If a procedure assumes that software is installed, a project is open, a dataset is loaded, or a particular configuration exists, state this before the instructions begin.

## 6. Visual Documentation

### 6.1. Purpose of screenshots

Screenshots and illustrations must support the execution of instructions.

They should help users identify interface elements, understand the current state, and verify that they are performing the correct action.

Images must not be included merely for decoration.

### 6.2. Screenshot accuracy

Screenshots must represent the actual application interface and the relevant software version.

When interface changes make a screenshot misleading or outdated, it must be updated.

### 6.3. Annotations

Use arrows, highlights, numbered markers, and other visual annotations when they improve clarity.

Annotations must be unambiguous and must not obscure relevant interface elements.

### 6.4. Text and visual balance

Screenshots do not replace written instructions.

Every important action must also be described in text so that users do not have to guess what an image is intended to demonstrate.

## 7. Task-Oriented Structure

Each guide should focus on a clearly defined user task or closely related set of tasks.

A guide should generally contain:

- Title and purpose.
- Applicable software version.
- Prerequisites.
- Initial conditions.
- Step-by-step instructions.
- Expected results.
- Relevant warnings and troubleshooting information.

Organize instructions in the order in which users need them.

Avoid mixing practical instructions with extensive explanations of internal architecture or algorithmic theory. Link to the corresponding technical documentation when additional background is necessary.

## 8. Verification and Review

### 8.1. Verification levels

Each guide must indicate its verification status.

Use the following statuses:

- **Independently Verified:** The procedure was successfully completed by a person other than the author, who was not already familiar with the procedure.
- **Author Verified:** The author successfully completed the documented procedure.
- **Not Verified:** The procedure has not undergone practical verification.

Independent verification is preferred but is not mandatory for publication.

### 8.2. Verification Metadata

Each guide must maintain structured verification metadata.

Metadata must be machine-readable and used as the source for generating the corresponding PDF metadata and visible verification information.

The metadata should include:

- Overall verification status.
- Last verified software version.
- Whether the current applicable software version has been verified.
- Date of the last verification.
- Identity or role of the verifier, where appropriate.

For example:

```yaml
verification:
  overall_status: independently_verified
  last_verified_version: 0.1.0
  current_version_verified: false
  last_verified_date: 2026-12-20
  verified_by: independent_reviewer
```

#### PDF Metadata

When generating a PDF, structured guide metadata must be transferred to the document metadata:

- Standard PDF metadata fields should be populated where applicable.
- Extended metadata should be stored using XMP, including custom Las2Therion metadata fields where appropriate.
- Metadata should remain accessible to PDF tools and applications that support the corresponding fields.

The PDF generation process must not silently discard the structured metadata.

#### Visible Verification Information

Important verification information must also be displayed within the PDF itself.

At minimum, the guide must visibly identify its verification status, applicable software version, and whether the current applicable version has been verified.

This ensures that verification information remains accessible even when a PDF viewer does not display extended metadata.

The structured metadata, PDF metadata, and visible information must remain consistent.

### 8.3. Partial verification

Verification may be tracked by individual sections or procedures when only part of a guide has been checked.

Do not mark an entire guide as currently verified merely because some of its procedures were tested.

Clearly identify which parts have and have not been verified.

### 8.4. Reverification

Substantial changes to the documented procedure, interface, prerequisites, or expected behavior require verification of the affected content.

A guide must not claim current-version verification based solely on a successful test against an older software version.

## 9. Error Handling and Troubleshooting

Guides should address relevant problems that users are likely to encounter.

Where appropriate:

- Explain how to recognize an error.
- Describe its likely cause when known.
- Provide concrete recovery steps.
- Warn about destructive or irreversible actions.
- Explain how to confirm successful recovery.

Keep the primary procedure focused. Extensive troubleshooting material may be placed in a separate section or guide.

Do not invent explanations for errors whose causes are unknown.

## 10. Versioning and Maintenance

Each guide must have its own version number.

The guide must also identify the applicable Las2Therion software version or version range.

Changes to a guide should reflect changes in the actual software and its documented behavior.

Translated guides must identify the version of the English original from which they were produced.

When the canonical guide changes, review its translations and update them as necessary.

## 11. Documentation Integrity

All guides must accurately represent the actual software and its behavior.

Do not:

- Describe unavailable functionality as implemented.
- Present unverified procedures as verified.
- Omit important prerequisites or warnings.
- Use outdated screenshots without indicating relevant differences.
- Introduce undocumented behavior in translations.
- Claim compatibility with software versions that have not been adequately assessed.

When behavior is uncertain or version-dependent, state this explicitly.
