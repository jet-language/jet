use std::{fs, io};

fn main() -> io::Result<()> {
    let count: usize = io::read_to_string(io::stdin())?.trim().parse().unwrap();
    fs::create_dir("renames.d")?;
    for i in 0..count {
        fs::File::create(format!("renames.d/new-{i}"))?;
    }
    for i in 0..count {
        fs::rename(format!("renames.d/new-{i}"), format!("renames.d/done-{i}"))?;
    }
    let mut renamed = 0;
    for entry in fs::read_dir("renames.d")? {
        renamed += entry?.file_name().to_string_lossy().starts_with("done-") as usize;
    }
    for i in 0..count {
        fs::remove_file(format!("renames.d/done-{i}"))?;
    }
    fs::remove_dir("renames.d")?;
    println!("{renamed} renamed");
    Ok(())
}
