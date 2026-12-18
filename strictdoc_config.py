# Copyright (c) 2026 Guillaume Galasso
# SPDX-License-Identifier: Apache-2.0
"""StrictDoc configuration: the requirements of docs/reqs/, linked to the code and the tests
that carry their @relation markers (CLAUDE.md, requirements rules). Run by scripts/trace.sh."""

from strictdoc.core.project_config import ProjectConfig


def create_config() -> ProjectConfig:
    return ProjectConfig(
        project_title="EdgeForesight requirements",
        project_features=["REQUIREMENT_TO_SOURCE_TRACEABILITY"],
        include_doc_paths=["docs/reqs/**"],
        source_root_path=".",
        include_source_paths=["src/**", "tests/**", "app/**"],
    )
