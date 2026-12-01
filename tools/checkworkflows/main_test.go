package main

import (
	"os"
	"path/filepath"
	"strings"
	"testing"
)

// 辅助：写临时 workflow 并跑 checkFile，返回 (错误列表, jobs)。
func check(t *testing.T, content string) ([]string, []string) {
	t.Helper()
	dir := t.TempDir()
	p := filepath.Join(dir, "wf.yml")
	if err := os.WriteFile(p, []byte(content), 0o644); err != nil {
		t.Fatal(err)
	}
	return checkFile(p, nil)
}

func checkExpect(t *testing.T, content, expect string) ([]string, []string) {
	t.Helper()
	dir := t.TempDir()
	p := filepath.Join(dir, "wf.yml")
	if err := os.WriteFile(p, []byte(content), 0o644); err != nil {
		t.Fatal(err)
	}
	var expectJobs []string
	for _, x := range strings.Split(expect, ",") {
		if x = strings.TrimSpace(x); x != "" {
			expectJobs = append(expectJobs, x)
		}
	}
	return checkFile(p, expectJobs)
}

// 一条固定到完整 commit SHA 并注释版本的 uses 行（与 .github/workflows 的写法一致）。
const pinnedUses = "actions/checkout@3d3c42e5aac5ba805825da76410c181273ba90b1 # v7"

// 最小合法 workflow（覆盖现有 ci.yml 的全部结构特性：顶层 permissions、
// 每 job timeout-minutes、uses 固定 SHA + 版本注释、块标量 run）。
const goodWF = "name: CI" + "\n" +
	"on:" + "\n" +
	"  push:" + "\n" +
	"    branches: [main]" + "\n" +
	"permissions:" + "\n" +
	"  contents: read" + "\n" +
	"jobs:" + "\n" +
	"  build:" + "\n" +
	"    runs-on: ubuntu-24.04" + "\n" +
	"    timeout-minutes: 20" + "\n" +
	"    steps:" + "\n" +
	"      - uses: " + pinnedUses + "\n" +
	"      - name: 构建" + "\n" +
	"        run: |" + "\n" +
	"          echo '多行脚本里有 YAML 形状文本'" + "\n" +
	"          jobs: fake" + "\n" +
	"          needs: [不存在的job]" + "\n" +
	"          uses: actions/checkout@v7" + "\n" +
	"  test:" + "\n" +
	"    needs: build" + "\n" +
	"    runs-on: ubuntu-24.04" + "\n" +
	"    timeout-minutes: 20" + "\n" +
	"    steps:" + "\n" +
	"      - run: go test ./..." + "\n"

func TestGoodWorkflowPasses(t *testing.T) {
	errs, jobs := check(t, goodWF)
	if len(errs) != 0 {
		t.Fatalf("合法 workflow 不应报错: %v", errs)
	}
	// jobs 必须按文档顺序；块标量里的「jobs: fake」不得被解析成 job
	want := "build,test"
	if got := strings.Join(jobs, ","); got != want {
		t.Fatalf("jobs 应为 %q（文档顺序，且块标量内容不算），实际 %q", want, got)
	}
}

func TestMissingRunsOnAndSteps(t *testing.T) {
	errs, _ := check(t, "jobs:\n  a:\n    steps: []\n  b:\n    runs-on: ubuntu\n")
	joined := strings.Join(errs, "; ")
	if !strings.Contains(joined, "a 缺少 runs-on") {
		t.Fatalf("应报 a 缺少 runs-on: %v", errs)
	}
	if !strings.Contains(joined, "b 缺少 steps") {
		t.Fatalf("应报 b 缺少 steps: %v", errs)
	}
}

func TestStepNeedsUsesOrRun(t *testing.T) {
	errs, _ := check(t, "jobs:\n  a:\n    runs-on: ubuntu\n    steps:\n      - name: 只有名字\n")
	if len(errs) == 0 || !strings.Contains(strings.Join(errs, "; "), "既没有 uses 也没有 run") {
		t.Fatalf("应报 step 缺 uses/run: %v", errs)
	}
}

func TestNeedsReferenceAndFlowList(t *testing.T) {
	// flow 序列 needs: [x, y] 必须拆开校验（2026-10-30 Go 版初版漏了它，
	// release.yml 的 needs: [package-macos,...] 被当成一个字符串）
	errs, _ := check(t, "jobs:\n  a:\n    runs-on: ubuntu\n    steps:\n      - run: x\n  b:\n    needs: [a, 不存在]\n    runs-on: ubuntu\n    steps:\n      - run: y\n")
	joined := strings.Join(errs, "; ")
	if !strings.Contains(joined, "不存在的 job: 不存在") {
		t.Fatalf("应报 flow 序列里不存在的 job: %v", errs)
	}
	if strings.Contains(joined, "[") {
		t.Fatalf("needs 不应被当整体字符串: %v", errs)
	}
}

func TestNeedsCycle(t *testing.T) {
	errs, _ := check(t, "jobs:\n  a:\n    needs: b\n    runs-on: ubuntu\n    steps:\n      - run: x\n  b:\n    needs: a\n    runs-on: ubuntu\n    steps:\n      - run: y\n")
	if len(errs) == 0 || !strings.Contains(strings.Join(errs, "; "), "环") {
		t.Fatalf("应报 needs 成环: %v", errs)
	}
}

func TestExpectJobs(t *testing.T) {
	_, jobs := checkExpect(t, goodWF, "build,test")
	if len(jobs) != 2 {
		t.Fatalf("应有 2 个 job")
	}
	errs, _ := checkExpect(t, goodWF, "build,不存在的job")
	joined := strings.Join(errs, "; ")
	if !strings.Contains(joined, "缺少预期 job: 不存在的job") {
		t.Fatalf("应报缺少预期 job: %v", errs)
	}
}

func TestNoJobs(t *testing.T) {
	errs, _ := check(t, "name: 只有名字\n")
	if len(errs) == 0 || !strings.Contains(strings.Join(errs, "; "), "没有 jobs") {
		t.Fatalf("应报没有 jobs: %v", errs)
	}
}

// 以 goodWF 为模板替换其中一处 uses 行，跑 checkFile。
func checkWithUses(t *testing.T, uses string) []string {
	t.Helper()
	errs, _ := check(t, strings.Replace(goodWF, "- uses: "+pinnedUses, "- uses: "+uses, 1))
	return errs
}

func TestUsesMustBePinnedToSHA(t *testing.T) {
	// 双向：浮动 tag 必须报错；固定 40 位 SHA + 版本注释必须通过。
	errs := checkWithUses(t, "actions/checkout@v7")
	if len(errs) != 1 || !strings.Contains(errs[0], "固定到完整 commit SHA") {
		t.Fatalf("浮动 tag @v7 应恰好报一条 SHA 错误: %v", errs)
	}
	if errs := checkWithUses(t, "actions/checkout@3d3c42e5aac5ba805825da76410c181273ba90b1 # v7"); len(errs) != 0 {
		t.Fatalf("固定 SHA + 版本注释不应报错: %v", errs)
	}
	// 短 SHA 不算固定。
	errs = checkWithUses(t, "actions/checkout@3d3c42e # v7")
	if len(errs) != 1 || !strings.Contains(errs[0], "固定到完整 commit SHA") {
		t.Fatalf("短 SHA 应恰好报一条 SHA 错误: %v", errs)
	}
	// 固定了 SHA 但没注释版本：报「行尾必须注释版本」。
	errs = checkWithUses(t, "actions/checkout@3d3c42e5aac5ba805825da76410c181273ba90b1")
	if len(errs) != 1 || !strings.Contains(errs[0], "行尾必须注释版本") {
		t.Fatalf("缺版本注释应恰好报一条: %v", errs)
	}
	// 带破折号前缀与不带前缀两种缩进写法都要识别（step 的 uses 可与 name 分行）。
	errs = checkWithUses(t, "actions/setup-go@d8cbb8045d7f43706b9177cceb36c1f91a6644d5 # v7")
	if len(errs) != 0 {
		t.Fatalf("另一种固定写法不应报错: %v", errs)
	}
}

func TestUsesInBlockScalarNotChecked(t *testing.T) {
	// goodWF 的 run: | 块标量里故意放了一行 uses: actions/checkout@v7，
	// 它是脚本文本不是 step，TestGoodWorkflowPasses 已断言零错误；
	// 这里再把真正的 step uses 改坏，确认报错行号指向 step 那行而不是块标量里的那行。
	errs := checkWithUses(t, "actions/checkout@v7")
	if len(errs) != 1 {
		t.Fatalf("应恰好报一条 uses 错误: %v", errs)
	}
	// goodWF 里 step uses 在第 12 行（name/on/push/branches/permissions/contents/jobs/build/runs-on/timeout/steps 之后）。
	if !strings.Contains(errs[0], ":12: uses 必须固定到完整 commit SHA") {
		t.Fatalf("报错应定位到 step 的 uses 行（第 12 行）: %v", errs)
	}
}

func TestJobTimeoutMinutesRequired(t *testing.T) {
	// 双向：缺 timeout-minutes 报错；补上后不再报。
	bad := strings.Replace(goodWF, "    timeout-minutes: 20\n    steps:\n      - uses: ", "    steps:\n      - uses: ", 1)
	errs, _ := check(t, bad)
	joined := strings.Join(errs, "; ")
	if !strings.Contains(joined, "job build 缺少 timeout-minutes") {
		t.Fatalf("应报 job build 缺少 timeout-minutes: %v", errs)
	}
	if strings.Contains(joined, "job test 缺少 timeout-minutes") {
		t.Fatalf("test job 有 timeout-minutes，不应误报: %v", errs)
	}
	if errs := checkWithUses(t, pinnedUses); len(errs) != 0 {
		t.Fatalf("全部 job 带 timeout-minutes 时不应报错: %v", errs)
	}
}

func TestTopLevelPermissionsRequired(t *testing.T) {
	// 双向：缺顶层 permissions 报错；有则不报（release.yml 的 release job 在 job 级
	// 覆盖 contents: write 不影响顶层声明）。
	bad := strings.Replace(goodWF, "permissions:\n  contents: read\n", "", 1)
	errs, _ := check(t, bad)
	joined := strings.Join(errs, "; ")
	if !strings.Contains(joined, "顶层缺少 permissions") {
		t.Fatalf("应报顶层缺少 permissions: %v", errs)
	}
	if strings.Contains(strings.Join(checkWithUses(t, pinnedUses), "; "), "permissions") {
		t.Fatalf("有顶层 permissions 时不应报错")
	}
}
