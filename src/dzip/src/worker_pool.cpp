// Copyright (C) 2025 ~ 2026 Uniontech Software Technology Co.,Ltd.
// SPDX-FileCopyrightText: 2026 UnionTech Software Technology Co., Ltd.
//
// SPDX-License-Identifier: GPL-3.0-or-later

#include "dzip/worker_pool.h"
#include "dzip/file_task.h"
#include "dzip/extractor.h"

namespace dzip {

template class WorkerPool<FileTask>;
template class WorkerPool<ExtractTask>;

} // namespace dzip

