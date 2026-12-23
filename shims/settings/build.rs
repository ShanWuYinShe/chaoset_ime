fn env_or(key: &str, fallback: &str) -> String {
    std::env::var(key).unwrap_or_else(|_| fallback.to_string())
}

/// Windows：复用 shims/windows/resources/chaoset.rc 模板生成图标 + VS_VERSION_INFO
/// （rc.exe 优先，windres 兜底）。此前这里只嵌 ico，设置中心 exe 的属性页没有
/// 产品名/公司/版本——三端 GUI app 必须带完整 app 信息的契约要求补齐。
fn emit_windows_resource(
    stem: &str,
    file_description: &str,
    internal_name: &str,
    original_filename: &str,
    out_dir: &str,
) {
    let manifest_dir = std::env::var("CARGO_MANIFEST_DIR").unwrap();
    let root = std::path::Path::new(&manifest_dir).join("../..");
    let resources = root.join("shims/windows/resources");
    let template_path = resources.join("chaoset.rc");
    println!("cargo:rerun-if-changed={}", template_path.display());
    println!(
        "cargo:rerun-if-changed={}",
        resources.join("chaoset.ico").display()
    );

    let Ok(template) = std::fs::read_to_string(&template_path) else {
        println!(
            "cargo:warning=未找到 {}，跳过 Windows 资源",
            template_path.display()
        );
        return;
    };
    let version = env_or("CHAOSET_BUILD_VERSION", "dev");
    let quad = env_or("CHAOSET_VERSION_QUAD", "0.0.0.0");
    let nums: Vec<&str> = quad.split('.').collect();
    let part = |i: usize| nums.get(i).copied().unwrap_or("0");
    let rc = template
        .replace("@EXTRA_RESOURCE@", "")
        .replace("@VERSION@", &version)
        .replace("@VERSION_QUAD@", &quad)
        .replace("@VER_MAJOR@", part(0))
        .replace("@VER_MINOR@", part(1))
        .replace("@VER_PATCH@", part(2))
        .replace("@VER_BUILD@", part(3))
        .replace("@FILE_TYPE@", "1")
        .replace("@FILE_DESCRIPTION@", file_description)
        .replace("@INTERNAL_NAME@", internal_name)
        .replace("@ORIGINAL_FILENAME@", original_filename);
    let rc_path = format!("{}/{stem}.rc", out_dir);
    if std::fs::write(&rc_path, rc).is_err() {
        return;
    }

    // GNU（mingw）目标由 windres 产出 COFF object 交给 ld；MSVC 目标优先 rc.exe
    // 产出 .res 交给 link.exe。中文说明必须按 UTF-8（65001）解释，否则属性页乱码。
    // 工作目录设为资源目录以解析模板里的 chaoset.ico 相对路径。
    let target_env = std::env::var("CARGO_CFG_TARGET_ENV").unwrap_or_default();
    if target_env != "gnu" {
        let res_path = format!("{}/{stem}.res", out_dir);
        let rc_ok = std::process::Command::new("rc.exe")
            .args(["/c", "65001", "/fo", &res_path, &rc_path])
            .current_dir(&resources)
            .status()
            .map(|s| s.success())
            .unwrap_or(false);
        if rc_ok {
            println!("cargo:rustc-link-arg={res_path}");
            return;
        }
    }

    let windres = if std::process::Command::new("x86_64-w64-mingw32-windres")
        .arg("--version")
        .status()
        .map(|s| s.success())
        .unwrap_or(false)
    {
        "x86_64-w64-mingw32-windres"
    } else {
        "windres"
    };
    let obj_path = format!("{}/{stem}_res.o", out_dir);
    let windres_ok = std::process::Command::new(windres)
        .args([
            "-c", "65001", "-I", ".", "-O", "coff", "-i", &rc_path, "-o", &obj_path,
        ])
        .current_dir(&resources)
        .status()
        .map(|s| s.success())
        .unwrap_or(false);
    if windres_ok {
        println!("cargo:rustc-link-arg={obj_path}");
    } else {
        println!(
            "cargo:warning=Windows 资源编译失败（rc.exe/windres 均不可用），发布前必须由 CI 校验"
        );
    }
}

fn main() {
    let out_dir = std::env::var("OUT_DIR").unwrap();
    // 候选窗独立 Slint 组件：编译产物供 macOS / Windows 壳经 slint-cpp 共用，
    // 与设置中心同一套 SVG 图标与矢量渲染，消除 GDI 手绘锯齿。
    // 注意：compile_with_config 会覆盖 SLINT_INCLUDE_GENERATED，必须在 app.slint 之前调用，
    // 再由 app.slint 恢复为 include_modules!() 默认使用的 app.rs。
    let candidate_config = slint_build::CompilerConfiguration::new()
        .with_style("fluent".into())
        .embed_resources(slint_build::EmbedResourcesKind::EmbedFiles);
    slint_build::compile_with_config("ui/candidate.slint", candidate_config)
        .expect("编译 Slint 候选窗模板失败");
    // 同时生成 Rust/C++ 两份共享定义（C++ 头落到 generated/candidate.h 随仓库提供）：
    // macOS / Windows 壳直接 include 这份产物，与设置中心共用同一份 Slint 视觉。
    // 固定放到 shims/settings/generated/（纳入版本控制），让 macOS/Windows 壳构建
    // 直接 include 同一份 Slint C++ 头，无需先跑一遍宿主侧的 cargo build。
    let manifest = std::env::var("CARGO_MANIFEST_DIR").unwrap();
    let gen_dir = std::path::Path::new(&manifest).join("generated");
    std::fs::create_dir_all(&gen_dir).unwrap();
    let cpp_header = gen_dir.join("candidate.h");
    let mut compiler_config = i_slint_compiler::CompilerConfiguration::new(
        i_slint_compiler::generator::OutputFormat::Cpp(Default::default()),
    );
    compiler_config.embed_resources = i_slint_compiler::EmbedResourcesKind::EmbedAllResources;
    compiler_config.style = Some("fluent".into());
    let mut diag = i_slint_compiler::diagnostics::BuildDiagnostics::default();
    let syn = i_slint_compiler::parser::parse_file("ui/candidate.slint", &mut diag).unwrap();
    let (doc, diag, _loader) = futures_lite::future::block_on(i_slint_compiler::compile_syntax_node(
        syn, diag, compiler_config.clone(),
    ));
    let _ = diag.check_and_exit_on_error();
    let mut generated = Vec::new();
    i_slint_compiler::generator::generate(
        i_slint_compiler::generator::OutputFormat::Cpp(Default::default()),
        &mut generated,
        Some(&cpp_header),
        &doc,
        &compiler_config,
    )
    .unwrap();
    let text = String::from_utf8(generated).unwrap();
    // 头文件头部集中保留 <slint.h>（供 slint-cpp 头文件搜索路径统一解析），
    // 其余生成 include 在下游构建脚本的 -I 中提供。
    let text = text
        .lines()
        .filter(|line| !line.starts_with("#include "))
        .collect::<Vec<_>>()
        .join("\n");
    let text = format!(
        "// This file is auto-generated from ui/candidate.slint\n#pragma once\n#include <slint.h>\n#include <cstdint>\n#include <array>\n#include <limits>\n#include <memory>\n#include <optional>\n\n{}\n",
        text.trim_start_matches("// This file is auto-generated\n#pragma once\n")
    );
    if std::fs::read_to_string(&cpp_header).ok().as_deref() != Some(text.as_str()) {
        std::fs::write(&cpp_header, text).unwrap();
    }
    slint_build::compile("ui/app.slint").expect("编译 Slint UI 模板失败");
    // 版本号由构建方注入（Makefile/build.sh 传 CHAOSET_BUILD_VERSION），
    // 变化时必须重编 main.rs，避免设置中心显示旧版本。显式转发成 rustc-env：
    // 只靠 ambient 环境变量时 cargo 无法据 build script 输出判断是否重建。
    println!("cargo:rerun-if-env-changed=CHAOSET_BUILD_VERSION");
    println!("cargo:rerun-if-env-changed=CHAOSET_VERSION_QUAD");
    if let Ok(version) = std::env::var("CHAOSET_BUILD_VERSION") {
        println!("cargo:rustc-env=CHAOSET_BUILD_VERSION={version}");
    }

    if std::env::var("CARGO_CFG_TARGET_OS").as_deref() != Ok("windows") {
        return;
    }
    emit_windows_resource(
        "chaoset_settings",
        "Chaoset 拼音输入法跨平台设置中心",
        "chaoset-settings",
        "chaoset-settings.exe",
        &out_dir,
    );
}
