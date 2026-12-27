# Algorithm Documentation Principles

**Version:** 1.0.0  
**Scope:** Algorithm and methodology documentation in Markdown (`.md`) files

## 1. Purpose

This document defines the principles and requirements for documenting algorithms used in Las2Therion.

The purpose is to ensure that algorithm documentation is technically rigorous, understandable, reproducible where possible, and useful for evaluating the suitability of methods for LiDAR-based cave reconstruction.

Algorithm documentation must explain not only what a method does, but also why it is used, how it works, under which conditions it is appropriate, and what limitations it has.

These principles apply to both original Las2Therion algorithms and externally developed algorithms integrated into the project. The required depth of documentation depends on the origin and modification status of the method.

## 2. General Principles

### 2.1. Mathematical and technical clarity

Algorithms must be described in terms of their actual mathematical and computational operations.

- Define mathematical notation before using it.
- Explain the meaning and dimensions of variables.
- Specify coordinate systems, units, conventions, and relevant assumptions.
- Distinguish mathematical definitions from implementation choices.
- Avoid informal descriptions that conceal important computational details.

### 2.2. Explain the method, not just its implementation

Documentation must describe the underlying method independently of its particular implementation.

Programming languages, libraries, frameworks, and application-specific details belong to implementation documentation.

An algorithm specification must remain meaningful if its implementation is rewritten or moved to another application.

### 2.3. No assumed algorithmic simplicity

An algorithm must not be left unexplained merely because it is established, widely used, or available as a ready-made library component.

The explanation may be concise when an authoritative external source provides the necessary theoretical foundation, but the reader must still understand the method's role in Las2Therion.

### 2.4. Distinguish established methods from original contributions

Documentation must clearly identify whether a method is:

- An original Las2Therion algorithm.
- An established algorithm used without substantial modification.
- An established algorithm adapted or extended by Las2Therion.
- A heuristic or engineering approach developed for a particular reconstruction problem.

Do not present an established method as an original contribution. Do not conceal project-specific modifications behind a citation to the original method.

## 3. Mathematical and Algorithmic Description

Where applicable, an algorithm specification should cover:

1. **Problem formulation** — the problem being solved and its relevance to the project.
2. **Inputs and outputs** — data structures, mathematical meaning, dimensions, coordinate systems, and units.
3. **Assumptions** — conditions under which the method is expected to work.
4. **Mathematical foundations** — relevant definitions, equations, metrics, and geometric relationships.
5. **Method description** — the actual sequence of operations and their purpose.
6. **Parameters** — names, meanings, types, units, valid ranges, defaults, and effects.
7. **Output interpretation** — what the result represents and how it should be interpreted.

Not every method requires an equally extensive treatment of every item. Omissions should be justified by the nature of the method, not by an assumption that the reader already knows it.

## 4. Justification and Method Selection

Algorithm documentation must explain why a particular method was selected.

For methods without formal correctness guarantees, justification is especially important.

Where relevant, discuss:

- **Motivation:** What problem motivates the method?
- **Rationale:** Why should the proposed approach work?
- **Alternatives:** What other approaches could solve the same problem?
- **Trade-offs:** What advantages and disadvantages does the method introduce?
- **Applicability:** Under which data and operating conditions is it appropriate?
- **Limitations:** Where can it fail or produce undesirable results?

Formal proofs must not be fabricated for heuristic or empirical methods.

Instead, provide an honest account of the reasoning behind the method and the evidence supporting its use.

Structured comparisons, tables, and SWOT analysis may be used where they help evaluate alternatives. No single comparison format is mandatory.

## 5. Numerical and Geometric Considerations

Because Las2Therion processes spatial measurements, algorithm documentation should address relevant numerical and geometric properties.

Depending on the method, this may include:

- Numerical precision and floating-point effects.
- Coordinate systems, transformations, and scaling.
- Spatial and temporal units.
- Measurement noise and uncertainty.
- Point-cloud density and non-uniform sampling.
- Missing, invalid, or outlier measurements.
- Sensitivity to parameter choices.
- Boundary conditions and degenerate cases.
- Computational complexity where it materially affects practical use.

Distinguish exact computational operations from assumptions and heuristics used to interpret noisy measurements.

For example, nearest-neighbour search can be precisely defined as a computational operation, while the choice of distance metric and the interpretation of the resulting correspondence may involve heuristic assumptions.

## 6. Worked Examples and Validation

Practical examples should follow the theoretical and algorithmic explanation.

Their purpose is to verify understanding and demonstrate how the method behaves on actual or representative data.

Where appropriate, examples should show:

- Input point cloud or relevant data.
- Parameters and configuration.
- Intermediate processing results.
- Final output.
- Visual comparison before and after processing.
- Interpretation of the observed result.

Synthetic examples may be used to isolate specific properties. Real survey data should be used when necessary to demonstrate practical applicability.

An example must not be presented as proof of general correctness. Clearly distinguish illustrative examples, controlled experiments, and empirical validation.

## 7. Limitations and Failure Modes

Documentation must explicitly describe known limitations.

Where relevant, identify:

- Data conditions that cause degraded results.
- Cases where the algorithm is unsuitable.
- Sensitivity to noise, density, geometry, or parameter selection.
- Known failure modes.
- Situations requiring manual inspection or alternative methods.

Do not hide uncertainty behind overly confident descriptions.

## 8. References and External Sources

When an established algorithm is used, cite authoritative sources describing its theoretical foundations.

Prefer original publications, established textbooks, and official technical documentation.

References must support the actual method being used. A citation alone does not explain project-specific adaptations or justify the suitability of a method for Las2Therion.

Where an external algorithm is modified, document the differences and their consequences.

## 9. Relationship with Implementation Documentation

Algorithm specifications describe the methodology independently of implementation.

Backend and frontend documentation should reference the relevant algorithm specification rather than reproduce its mathematical explanation.

Implementation-specific information belongs in the corresponding technical documentation, including:

- Software architecture.
- Data structures and interfaces.
- Library usage.
- Implementation details.
- Performance optimizations.
- Integration and error handling.

This separation establishes a single source of truth for each algorithm.

## 10. Documentation Integrity

All algorithm documentation must reflect the actual implemented or explicitly proposed method.

Distinguish clearly between:

- Theoretical properties.
- Expected behavior.
- Empirically observed behavior.
- Implementation-specific behavior.
- Known limitations and unresolved questions.

Do not claim guarantees that have not been established. Do not present an unvalidated hypothesis as an experimentally confirmed result.

Documentation must be updated when algorithmic behavior changes.
